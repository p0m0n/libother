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
    ThreadTimer* ThreadTimer::Instance()
    {
        static ThreadTimer _instance;
        return &_instance;
    }

    ThreadTimer::ThreadTimer(std::shared_ptr<Timer> timer)
        : _timer(timer ? std::move(timer) : std::make_shared<Timer>())
        , _running(false)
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

        // Захватываем мьютекс через unique_lock, чтобы при необходимости освободить его на время join().
        std::unique_lock<std::mutex> startLock(_mutex);
        if (_running)
            return;

        // Если предыдущий поток всё ещё joinable (например, после вызова Stop() из колбэка),
        // переносим его в локальную переменную и ждём завершения ВНЕ мьютекса (защита от AB-BA deadlock).
        while (_thread.joinable())
        {
            // Защита от самоблокировки, если Start() вызван из самого завершающегося рабочего потока.
            if (_thread.get_id() == std::this_thread::get_id())
                return;

            // Забираем владение старым потоком под мьютексом.
            std::thread oldThread = std::move(_thread);
            // Освобождаем мьютекс, чтобы старый рабочий поток мог корректно выйти из цикла.
            startLock.unlock();
            // Ожидаем завершения старого потока.
            oldThread.join();
            // Повторно захватываем мьютекс и перепроверяем состояние _running.
            startLock.lock();
            if (_running)
                return;
        }

        // Устанавливаем флаг активности до запуска рабочего потока.
        _running = true;

        try
        {
            // Создаём фоновый рабочий поток под защитой try/catch на случай нехватки ресурсов ОС.
            _thread = std::thread([this, sleepMs]()
                {
                    std::unique_lock<std::mutex> lock(_mutex);
                    while (_running)
                    {
                        // ФАЗА 1: Ожидание задач, если список пуст.
                        if (_timer->TimerList().empty())
                        {
                            _cond_v.wait(lock, [this]
                                {
                                    return !_running || !_timer->TimerList().empty();
                                });
                        }

                        if (!_running)
                            break;

                        // ФАЗА 2: Проверяем таймауты и собираем сработавшие колбэки ПОД мьютексом.
                        std::vector<std::shared_ptr<ICallable>> dueCallbacks;
                        for (const auto& [id, _] : _timer->TimerList())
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
                        if (!_running)
                            break;

                        _cond_v.wait_for(lock, std::chrono::milliseconds(sleepMs), [this, wakeupSnapshot]
                            {
                                return !_running || _wakeupCounter != wakeupSnapshot;
                            });
                    }
                });
        }
        catch (...)
        {
            // При ошибке создания std::thread сбрасываем _running в false, чтобы контроллер не завис в активном состоянии.
            _running = false;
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
            // Захватываем мьютекс для синхронизированного доступа к _running и _thread.
            std::lock_guard<std::mutex> lock(_mutex);
            if (_running)
            {
                _running = false;
                ++_wakeupCounter;
                needNotify = true;
            }

            // Всегда переносим joinable-поток в worker под мьютексом (даже если _running уже false),
            // если Stop() вызван не из самого фонового потока — это устраняет data race, UAF и std::terminate().
            if (_thread.joinable() && _thread.get_id() != std::this_thread::get_id())
            {
                worker = std::move(_thread);
            }
        }

        // Будим рабочий поток вне мьютекса, если флаг _running был переведён в false.
        if (needNotify)
        {
            _cond_v.notify_all();
        }

        // Дожидаемся завершения рабочего потока без удержания мьютекса.
        if (worker.joinable())
        {
            worker.join();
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
}
