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
 
#include "ThreadTimer.h"

namespace other::time::timer
{
    // Возвращает единственный глобальный экземпляр контроллера таймеров (потокобезопасный синглтон Мейерса).
    ThreadTimer* ThreadTimer::Instance()
    {
        static ThreadTimer instance;
        return &instance;
    }

    ThreadTimer::ThreadTimer(std::shared_ptr<Timer> timer)
        : _timer(timer ? std::move(timer) : std::make_shared<Timer>())
        , _workerThreadId()
        , _running(false)
        , _stopping(false)
        , _runGeneration(0)
        , _wakeupCounter(0)
    {
    }

    ThreadTimer::~ThreadTimer()
    {
        Stop();
    }

    bool ThreadTimer::IsRunning() const
    {
        return _running.load();
    }

    void ThreadTimer::Start(int sleepMilliseconds)
    {
        // Гарантируем положительный интервал ожидания (не менее 1 мс).
        const int sleepMs = (sleepMilliseconds > 0) ? sleepMilliseconds : 1;

        // Захватываем мьютекс через unique_lock, чтобы ожидать завершения остановки или выполнять join() вне блокировки.
        std::unique_lock<std::mutex> startLock(_mutex);

        // Защита от самоблокировки, если Start() вызван из самого активного или завершающегося рабочего потока.
        if (_workerThreadId != std::thread::id() && _workerThreadId == std::this_thread::get_id())
            return;

        // Дожидаемся завершения любой параллельной остановки и освобождения предыдущего joinable-потока.
        while (_stopping || _thread.joinable())
        {
            if (_stopping)
            {
                // Ждём, пока параллельный Stop() или Start() завершит join() предыдущего рабочего потока.
                _cond_v.wait(startLock, [this]() { return !_stopping; });
                continue;
            }

            // Если контроллер уже запущен другим потоком — повторный запуск не требуется.
            if (_running)
                return;

            // Защита от самоблокировки на случай, если поток сменился на текущий.
            if (_thread.get_id() == std::this_thread::get_id())
                return;

            // Помечаем фазу остановки и забираем владение старым потоком для join() вне мьютекса.
            _stopping = true;
            std::thread oldThread = std::move(_thread);
            startLock.unlock();
            _cond_v.notify_all();
            oldThread.join();

            // Возвращаем блокировку, сбрасываем состояние остановки и уведомляем ожидающие потоки.
            startLock.lock();
            _workerThreadId = std::thread::id();
            _stopping = false;
            _cond_v.notify_all();
        }

        if (_running)
            return;

        // Увеличиваем поколение запуска и устанавливаем флаг активности до создания потока.
        const uint64_t myGen = ++_runGeneration;
        _running = true;

        try
        {
            // Создаём фоновый рабочий поток под защитой try/catch на случай нехватки ресурсов ОС.
            _thread = std::thread([this, sleepMs, myGen]()
                {
                    std::unique_lock<std::mutex> lock(_mutex);
                    while (_running && _runGeneration == myGen)
                    {
                        // ФАЗА 1: Ожидание задач, если список пуст.
                        if (_timer->Timers().empty())
                        {
                            _cond_v.wait(lock, [this, myGen]
                                {
                                    return !_running || _runGeneration != myGen || !_timer->Timers().empty();
                                });
                        }

                        if (!_running || _runGeneration != myGen)
                            break;

                        // ФАЗА 2: Проверяем таймауты и собираем сработавшие колбэки ПОД мьютексом.
                        std::vector<std::shared_ptr<ICallable>> dueCallbacks;
                        for (const auto& [id, _] : _timer->Timers())
                        {
                            if (auto cb = _timer->PollDueCallback(id))
                            {
                                dueCallbacks.push_back(std::move(cb));
                            }
                        }

                        const uint64_t wakeupSnapshot = _wakeupCounter;

                        // ФАЗА 3: Вызываем колбэки БЕЗ мьютекса, перехватывая исключения,
                        // чтобы фоновый поток не завершился через std::terminate().
                        lock.unlock();

                        for (const auto& cb : dueCallbacks)
                        {
                            try
                            {
                                cb->callAfterTimeout();
                            }
                            catch (...)
                            {
#if LIBOTHER_DEBUG
                                std::cerr << "ERROR: unhandled exception in timer callback." << std::endl;
#endif
                            }
                        }

                        // Освобождаем shared_ptr на колбэки ДО повторного захвата мьютекса,
                        // чтобы их деструкторы никогда не выполнялись под _mutex.
                        dueCallbacks.clear();

                        // ФАЗА 4: Ожидание следующего цикла с немедленным пробуждением при изменениях.
                        lock.lock();
                        if (!_running || _runGeneration != myGen)
                            break;

                        _cond_v.wait_for(lock, std::chrono::milliseconds(sleepMs), [this, wakeupSnapshot, myGen]
                            {
                                return !_running || _runGeneration != myGen || _wakeupCounter != wakeupSnapshot;
                            });
                    }
                });

            // Фиксируем идентификатор запущенного рабочего потока до освобождения мьютекса.
            _workerThreadId = _thread.get_id();
        }
        catch (...)
        {
            // При ошибке создания std::thread сбрасываем состояние, чтобы контроллер не завис в активном состоянии.
            _running = false;
            _workerThreadId = std::thread::id();
            throw;
        }
    }

    void ThreadTimer::Stop()
    {
        // Локальная переменная для безопасного join() после освобождения мьютекса.
        std::thread worker;
        // Флаг необходимости оповестить condition_variable.
        bool needNotify = false;
        {
            // Захватываем мьютекс через unique_lock для возможного ожидания завершения параллельного Stop().
            std::unique_lock<std::mutex> lock(_mutex);
            const bool isWorkerThread = (_workerThreadId != std::thread::id() && _workerThreadId == std::this_thread::get_id());

            // Если другой поток уже выполняет остановку (join), внешние потоки обязаны дождаться завершения,
            // чтобы Stop() и ~ThreadTimer() никогда не возвращались при живом рабочем потоке.
            if (_stopping)
            {
                if (isWorkerThread)
                    return;

                _cond_v.wait(lock, [this]() { return !_stopping; });
                return;
            }

            if (_running)
            {
                _running = false;
                ++_runGeneration;
                ++_wakeupCounter;
                needNotify = true;
            }

            // Переносим joinable-поток в worker под мьютексом (даже если _running уже false),
            // если Stop() вызван не из самого фонового потока — это устраняет data race, UAF и std::terminate().
            if (_thread.joinable() && !isWorkerThread)
            {
                _stopping = true;
                worker = std::move(_thread);
                needNotify = true;
            }
        }

        // Будим рабочий поток вне мьютекса для немедленного выхода из ожидания.
        if (needNotify)
        {
            _cond_v.notify_all();
        }

        // Дожидаемся завершения рабочего потока без удержания мьютекса, затем снимаем флаг _stopping.
        if (worker.joinable())
        {
            worker.join();

            {
                std::lock_guard<std::mutex> finishLock(_mutex);
                _workerThreadId = std::thread::id();
                _stopping = false;
            }
            _cond_v.notify_all();
        }
    }

    uint64_t ThreadTimer::CreateTimer(const DateTime& startTime, const DateTime& endTime, std::shared_ptr<ICallable> callable, const std::string& title)
    {
        uint64_t newId;
        {
            std::lock_guard<std::mutex> lock(_mutex);
            newId = _timer->CreateTimer(startTime, endTime, std::move(callable), title);
            ++_wakeupCounter;
        }

        _cond_v.notify_all();
        return newId;
    }

    void ThreadTimer::StartTimer(uint64_t id)
    {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _timer->StartTimer(id);
            ++_wakeupCounter;
        }
        _cond_v.notify_all();
    }

    void ThreadTimer::StopTimer(uint64_t id)
    {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _timer->StopTimer(id);
            ++_wakeupCounter;
        }
        _cond_v.notify_all();
    }

    void ThreadTimer::PauseTimer(uint64_t id)
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _timer->PauseTimer(id);
    }

    void ThreadTimer::ResumeTimer(uint64_t id)
    {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _timer->ResumeTimer(id);
            ++_wakeupCounter;
        }
        _cond_v.notify_all();
    }

    void ThreadTimer::RestartTimer(uint64_t id, const DateTime& startTime, const DateTime& endTime)
    {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _timer->RestartTimer(id, startTime, endTime);
            ++_wakeupCounter;
        }
        _cond_v.notify_all();
    }

    TimeSpan ThreadTimer::ElapsedTime(uint64_t id) const
    {
        std::lock_guard<std::mutex> lock(_mutex);
        return _timer->ElapsedTime(id);
    }

    TimeSpan ThreadTimer::RemainingTime(uint64_t id) const
    {
        std::lock_guard<std::mutex> lock(_mutex);
        return _timer->RemainingTime(id);
    }

    uint64_t ThreadTimer::FindTimerIdFromTitle(const std::string& title) const
    {
        std::lock_guard<std::mutex> lock(_mutex);
        return _timer->FindTimerIdFromTitle(title);
    }

    uint64_t ThreadTimer::RemoveStopTimers()
    {
        std::lock_guard<std::mutex> lock(_mutex);
        return _timer->RemoveStopTimers();
    }

    uint64_t ThreadTimer::TotalTimersCreated() const
    {
        std::lock_guard<std::mutex> lock(_mutex);
        return _timer->TotalTimersCreated();
    }
    // Формирует подробный текстовый дамп состояния ThreadTimer в виде строки.
    std::string ThreadTimer::Dump() const
    {
        std::ostringstream stream;
        std::lock_guard<std::mutex> lock(_mutex);
        stream << "=== ThreadTimer Dump ===\n";
        stream << "Running  : " << (_running.load(std::memory_order_acquire) ? "true" : "false") << '\n';
        stream << "Stopping : " << (_stopping ? "true" : "false") << '\n';
        if (_timer)
            stream << _timer->Dump();
        else
            stream << "Timer    : <null>\n";
         return stream.str();
    }
}
