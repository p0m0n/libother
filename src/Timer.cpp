/*
 * Copyright (C) 2026 p0m0n <https://github.com/p0m0n/libother>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
 
#include "Timer.h"


namespace other::time::timer
{
    // Возвращает текущее время в том же DateTimeKind, что и переданный тип (Local -> Now, иначе UtcNow).
    static DateTime NowForKind(DateTimeKind kind)
    {
        return (kind == DateTimeKind::Local) ? DateTime::Now() : DateTime::UtcNow();
    }

    // Нормализует пару временных меток при несовпадении их DateTimeKind, приводя обе к UTC.
    static void NormalizeTimerBounds(const DateTime& startIn, const DateTime& endIn, DateTime& startOut, DateTime& endOut)
    {
        // Если оба значения имеют одинаковый DateTimeKind, оставляем их без преобразования.
        if (startIn.Kind() == endIn.Kind())
        {
            startOut = startIn;
            endOut   = endIn;
            return;
        }

        // Приводим Local к UTC через ToUniversalTime(), а Unspecified трактуем как UTC без вызова mktime.
        auto toUtc = [](const DateTime& dt) -> DateTime
        {
            if (dt.Kind() == DateTimeKind::Local)
                return dt.ToUniversalTime();
            return DateTime::SpecifyKind(dt, DateTimeKind::Utc);
        };

        startOut = toUtc(startIn);
        endOut   = toUtc(endIn);
    }

    Timer::Timer(uint64_t timerId) : _timerId(timerId), _totalCreated(0)
    {
    }

    // Создаёт новый таймер и регистрирует его в системе в состоянии паузы.
    uint64_t Timer::CreateTimer(const DateTime& startTime, const DateTime& endTime, std::shared_ptr<ICallable> callable, const std::string& title)
    {
        // Нормализуем DateTimeKind до изменения счётчиков, чтобы при исключении состояние осталось консистентным.
        DateTime normStart;
        DateTime normEnd;
        NormalizeTimerBounds(startTime, endTime, normStart, normEnd);

        // Подбираем следующий уникальный ненулевой идентификатор, пропуская 0 и избегая коллизий при переполнении.
        do
        {
            ++_timerId;
            if (_timerId == 0)
                ++_timerId;
        } while (_timerList.find(_timerId) != _timerList.end());

        // Инициализируем запись таймера в состоянии ожидания запуска (на паузе).
        TimerInfo& timer   = _timerList[_timerId];
        // Увеличиваем независимый накопительный счётчик созданных таймеров после успешного размещения записи.
        _totalCreated += 1;
        timer._startTime   = normStart;
        timer._endTime     = normEnd;
        timer._pausedAt    = DateTime::Zero;
        timer._finishedAt  = DateTime::Zero;
        timer._pausedTicks = 0;
        timer._finish      = false;
        timer._paused      = true;
        timer._started     = false;
        timer._called      = false;
        timer._callable    = std::move(callable);
        timer._title       = title;

        return _timerId;
    }

    // Активирует таймер (снимает с паузы) по его идентификатору.
    void Timer::StartTimer(uint64_t id)
    {
        auto it = _timerList.find(id);
        if (it == _timerList.end())
            return;

        TimerInfo& timer = it->second;
        if (timer._finish)
            return;

        // Если таймер запускается впервые — помечаем его запущенным и снимаем с паузы.
        if (!timer._started)
        {
            timer._started     = true;
            timer._paused      = false;
            timer._pausedAt    = DateTime::Zero;
            timer._pausedTicks = 0;
            return;
        }

        // Если таймер уже был запущен и сейчас на паузе — корректно возобновляем с учётом паузы.
        if (timer._paused)
        {
            ResumeTimer(id);
        }
    }

    // Перезапускает существующий таймер с новыми временными границами.
    void Timer::RestartTimer(uint64_t id, const DateTime& startTime, const DateTime& endTime)
    {
        auto it = _timerList.find(id);
        if (it == _timerList.end())
            return;

        // Нормализуем новые временные границы на случай несовпадения DateTimeKind.
        DateTime normStart;
        DateTime normEnd;
        NormalizeTimerBounds(startTime, endTime, normStart, normEnd);

        // Полностью сбрасываем состояние таймера и сразу активируем его.
        TimerInfo& timer   = it->second;
        timer._startTime   = normStart;
        timer._endTime     = normEnd;
        timer._pausedAt    = DateTime::Zero;
        timer._finishedAt  = DateTime::Zero;
        timer._pausedTicks = 0;
        timer._called      = false;
        timer._finish      = false;
        timer._paused      = false;
        timer._started     = true;
    }

    // Выполняет логическую остановку таймера и помечает его на удаление.
    void Timer::StopTimer(uint64_t id)
    {
        auto it = _timerList.find(id);
        if (it == _timerList.end())
            return;

        TimerInfo& timer = it->second;
        if (timer._finish)
            return;

        // Если таймер уже был запущен, фиксируем точку заморозки ElapsedTime().
        if (timer._started)
        {
            timer._finishedAt = timer._paused ? timer._pausedAt : NowForKind(timer._endTime.Kind());
        }

        timer._finish = true;
    }

    // Приостанавливает работу таймера и фиксирует момент начала паузы.
    void Timer::PauseTimer(uint64_t id)
    {
        auto it = _timerList.find(id);
        if (it == _timerList.end())
            return;

        TimerInfo& timer = it->second;
        // Игнорируем паузу, если таймер завершён, ещё не запускался или уже находится на паузе.
        if (timer._finish || !timer._started || timer._paused)
            return;

        // Фиксируем момент постановки на паузу для последующего сдвига _endTime и заморозки ElapsedTime().
        timer._pausedAt = NowForKind(timer._endTime.Kind());
        timer._paused   = true;
    }

    // Возобновляет работу ранее приостановленного таймера.
    void Timer::ResumeTimer(uint64_t id)
    {
        auto it = _timerList.find(id);
        if (it == _timerList.end())
            return;

        TimerInfo& timer = it->second;
        if (timer._finish)
            return;

        // Если таймер ещё ни разу не запускался — активируем его без сдвига _endTime.
        if (!timer._started)
        {
            timer._started     = true;
            timer._paused      = false;
            timer._pausedAt    = DateTime::Zero;
            timer._pausedTicks = 0;
            return;
        }

        // Если таймер уже активен (не на паузе) — повторный вызов игнорируем.
        if (!timer._paused)
            return;

        // Вычисляем длительность текущей паузы в тиках.
        const DateTime now = NowForKind(timer._endTime.Kind());
        const int64_t pauseDurationTicks = (now > timer._pausedAt) ? (now.Ticks() - timer._pausedAt.Ticks()) : 0LL;

        // Вычисляем новый дедлайн срабатывания до изменения полей таймера (строгая гарантия безопасности исключений).
        const DateTime newEnd = timer._endTime.AddTicks(pauseDurationTicks);

        // Накапливаем суммарное время пауз, обновляем дедлайн и снимаем флаг паузы.
        timer._pausedTicks += pauseDurationTicks;
        timer._endTime      = newEnd;
        timer._pausedAt     = DateTime::Zero;
        timer._paused       = false;
    }

    // Проверяет наступление времени срабатывания, обновляет состояние таймера и извлекает колбэк.
    std::shared_ptr<ICallable> Timer::PollDueCallback(uint64_t id)
    {
        auto it = _timerList.find(id);
        if (it == _timerList.end())
            return nullptr;

        TimerInfo& timer = it->second;
        if (timer._finish || timer._paused || !timer._started)
            return nullptr;

        // Выбираем текущее время в том же DateTimeKind, что и нормализованные границы таймера.
        const DateTime now = NowForKind(timer._endTime.Kind());

        if (now < timer._startTime)
            return nullptr;

        if (now >= timer._endTime)
        {
            // Помечаем таймер завершенным до вызова колбэка и фиксируем время завершения.
            timer._finish     = true;
            timer._finishedAt = now;

            if (timer._callable && !timer._called)
            {
                timer._called = true;
                return timer._callable;
            }
        }

        return nullptr;
    }

    // Проверяет срабатывание таймера и при наступлении срока синхронно вызывает `callAfterTimeout()`.
    void Timer::CheckTimeout(uint64_t id)
    {
        std::shared_ptr<ICallable> callable = PollDueCallback(id);
        if (!callable)
            return;

        try
        {
            callable->callAfterTimeout();
        }
        catch (...)
        {
#if LIBOTHER_DEBUG
            auto it = _timerList.find(id);
            std::cout << "ERROR: in timer: " << (it != _timerList.end() ? it->second._title : "unknown") << std::endl;
#endif
            throw;
        }
    }

    // Возвращает время, прошедшее с момента старта таймера (за вычетом пауз).
    TimeSpan Timer::ElapsedTime(uint64_t id) const
    {
        const auto it = _timerList.find(id);
        if (it == _timerList.end())
            return TimeSpan::Zero;

        const TimerInfo& timer = it->second;
        // До первого запуска таймера прошедшее время всегда равно нулю.
        if (!timer._started)
            return TimeSpan::Zero;

        // Выбираем опорную точку времени: момент завершения, момент паузы или текущее время.
        DateTime refTime;
        if (timer._finish)
        {
            refTime = timer._finishedAt;
        }
        else if (timer._paused)
        {
            refTime = timer._pausedAt;
        }
        else
        {
            refTime = NowForKind(timer._endTime.Kind());
        }

        // Если опорная точка раньше времени старта — возвращаем ноль.
        if (refTime <= timer._startTime)
            return TimeSpan::Zero;

        // Вычитаем накопленное время пауз и защищаемся от отрицательного значения.
        const int64_t elapsedTicks = (refTime.Ticks() - timer._startTime.Ticks()) - timer._pausedTicks;
        return (elapsedTicks > 0) ? TimeSpan(elapsedTicks) : TimeSpan::Zero;
    }

    // Возвращает время, оставшееся до срабатывания таймера.
    TimeSpan Timer::RemainingTime(uint64_t id) const
    {
        const auto it = _timerList.find(id);
        if (it == _timerList.end())
            return TimeSpan::Zero;

        const TimerInfo& timer = it->second;
        if (timer._finish || timer._paused || !timer._started)
            return TimeSpan::Zero;

        const DateTime now = NowForKind(timer._endTime.Kind());

        if (now >= timer._endTime)
            return TimeSpan::Zero;

        return TimeSpan(timer._endTime.Ticks() - now.Ticks());
    }

    // Удаляет из внутреннего хранилища все завершённые и остановленные таймеры (`_finish == true`).
    uint64_t Timer::RemoveStopTimers()
    {
        uint64_t result = 0;
        for (auto it = _timerList.begin(); it != _timerList.end();)
        {
            if (it->second._finish)
            {
                it = _timerList.erase(it);
                result++;
            }
            else
            {
                ++it;
            }
        }
        return result;
    }

    // Возвращает общее количество созданных таймеров (накопительный счётчик).
    uint64_t Timer::TotalTimersCreated() const
    {
        return _totalCreated;
    }

    // Ищет идентификатор таймера по его текстовому названию.
    uint64_t Timer::FindTimerIdFromTitle(const std::string& title) const
    {
        for (const auto& [id, info] : _timerList)
        {
            if (info._title == title)
                return id;
        }
        return 0;
    }
	
	// Ищет данные таймера по его уникальному идентификатору.
    const Timer::TimerInfo* Timer::FindTimerById(uint64_t id) const
    {
        // Ищем запись в ассоциативном контейнере по ключу id за O(log N).
        const auto it = _timerList.find(id);

        // Если таймер с указанным идентификатором не найден, возвращаем nullptr.
        if (it == _timerList.end())
            return nullptr;

        // Возвращаем константный указатель на найденную структуру TimerInfo без копирования.
        return &it->second;
    }

    // Возвращает главный массив всех таймеров.
    const Timer::timer_m& Timer::Timers() const
    {
        return _timerList;
    }
    // Формирует подробный текстовый дамп состояния Timer в виде строки.
    std::string Timer::Dump() const
    {
        std::ostringstream stream;
        auto boolStr = [](bool v) noexcept -> const char* { return v ? "true" : "false"; };

        stream << "=== Timer Dump ===\n";
        stream << "NextTimerId        : " << _timerId << '\n';
        stream << "TotalTimersCreated : " << _totalCreated << '\n';
        stream << "StoredTimers       : " << _timerList.size() << '\n';

        for (const auto& [id, info] : _timerList)
        {
            stream << "  [" << id << "] \"" << info._title << "\""
                   << " started=" << boolStr(info._started)
                   << " paused=" << boolStr(info._paused)
                   << " finish=" << boolStr(info._finish)
                   << " called=" << boolStr(info._called)
                   << " start=" << info._startTime.ToString("O")
                   << " end=" << info._endTime.ToString("O")
                   << " pausedTicks=" << info._pausedTicks << '\n';
        }
         return stream.str();
    }
}
