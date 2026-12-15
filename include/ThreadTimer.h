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

#ifndef LIBOTHER_THREAD_TIMER_H
#define LIBOTHER_THREAD_TIMER_H


#include "Define.h"
#include "Timer.h"


namespace other::time::timer
{
    /**
     * @class ThreadTimer
     * @brief Потокобезопасный контроллер для управления таймерами в отдельном фоновом потоке.
     *
     * Обеспечивает выполнение таймеров в фоновом рабочем потоке, защиту внутреннего хранилища
     * `Timer` с помощью `std::mutex` и пробуждение по событиям через `std::condition_variable`.
     * Пользовательские колбэки `ICallable::callAfterTimeout()` вызываются **вне блокировки мьютекса**,
     * что исключает взаимные блокировки при обращении к методам `ThreadTimer` изнутри колбэка.
     *
     * **Обработка исключений в колбэках:**
     * Любые исключения, выброшенные внутри `callAfterTimeout()`, перехватываются рабочим потоком,
     * чтобы не допустить аварийного завершения программы (`std::terminate`).
     */
    class ThreadTimer
    {
    private:
        mutable std::mutex      _mutex;         ///< Мьютекс для синхронизации доступа к данным класса `Timer`.
        std::shared_ptr<Timer>  _timer;         ///< Указатель на ядро логики таймеров (всегда не `nullptr`).
        std::condition_variable _cond_v;        ///< Условная переменная для ожидания и немедленного пробуждения потока.
        std::thread             _thread;         ///< Фоновый рабочий поток обработки таймеров.
        std::thread::id         _workerThreadId; ///< Идентификатор активного или завершаемого рабочего потока (для защиты от самоблокировки).
        std::atomic<bool>       _running;        ///< Атомарный флаг жизненного цикла фонового потока.
        bool                    _stopping;       ///< Флаг активного ожидания `join()` при остановке рабочего потока.
        uint64_t                _runGeneration;  ///< Счётчик поколений запуска рабочего потока для защиты от ABA-гонки.
        uint64_t                _wakeupCounter;  ///< Счётчик событий для немедленного пробуждения `wait_for`.

    public:
        ///////////////////////////////////////////////////////////////////////
        ///              СИНГЛТОН, КОНСТРУКТОРЫ И ДЕСТРУКТОР                ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Возвращает глобальный экземпляр контроллера таймеров (синглтон).
         * @return Указатель на единственный статический экземпляр `ThreadTimer`.
         * @note Инициализация синглтона потокобезопасна по стандарту C++11+.
         */
        static ThreadTimer* Instance();

        /**
         * @brief Создаёт контроллер `ThreadTimer` и связывает его с ядром `Timer`.
         * @param [in] timer Умный указатель на экземпляр `Timer`; если передан `nullptr`, автоматически создаётся новый объект `Timer`.
         * @note Фоновый поток в конструкторе не запускается — для запуска вызовите `Start()`.
         */
        explicit ThreadTimer(std::shared_ptr<Timer> timer = nullptr);

        /**
         * @brief Деструктор: безопасно останавливает фоновый поток, вызывая `Stop()`.
         * @note Гарантирует корректное завершение рабочего потока до разрушения внутренних полей.
         */
        virtual ~ThreadTimer();


        ///////////////////////////////////////////////////////////////////////
        ///                   УПРАВЛЕНИЕ ФОНОВЫМ ПОТОКОМ                    ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Проверяет, запущен ли фоновый поток обработки таймеров.
         * @return `true`, если рабочий поток активен; иначе `false`.
         * @note Потокобезопасен (читает атомарный флаг `_running`).
         */
        bool IsRunning() const;

        /**
         * @brief Запускает фоновый рабочий поток с заданным максимальным интервалом ожидания.
         * @param [in] sleepMilliseconds Максимальное время сна потока между проверками в миллисекундах (значения `< 1` приводятся к `1` мс).
         * @throws std::system_error Если ОС не смогла создать фоновый поток `std::thread` (при сбое флаг `_running` автоматически сбрасывается в `false`).
         * @note Повторный вызов при уже запущенном потоке игнорируется. Потокобезопасен.
         */
        void Start(int sleepMilliseconds = 100);

        /**
         * @brief Безопасно останавливает фоновый поток и дожидается его завершения (`join`).
         * @note Безопасен при повторном вызове, а также при вызове из самого фонового потока (в этом случае `join()` не вызывается во избежание deadlock).
         */
        void Stop();


        ///////////////////////////////////////////////////////////////////////
        ///                      УПРАВЛЕНИЕ ТАЙМЕРАМИ                       ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Создаёт новый таймер и регистрирует его в системе (в состоянии паузы).
         * @param [in] startTime Время старта таймера.
         * @param [in] endTime   Время завершения (срабатывания) таймера.
         * @param [in] callable  Обработчик срабатывания (опционально, по умолчанию `nullptr`).
         * @param [in] title     Текстовое название таймера (по умолчанию `"unknown"`).
         * @return Уникальный идентификатор созданного таймера (`id`).
         * @note Потокобезопасен; немедленно пробуждает фоновый поток. Для запуска отсчёта вызовите `StartTimer(id)`.
         */
        uint64_t CreateTimer(const DateTime& startTime, const DateTime& endTime, std::shared_ptr<ICallable> callable = nullptr, const std::string& title = "unknown");

        /**
         * @brief Активирует таймер (снимает с паузы).
         * @param [in] id Уникальный идентификатор таймера.
         * @note Потокобезопасен; при активации пробуждает фоновый поток.
         */
        void StartTimer(uint64_t id);

        /**
         * @brief Принудительно останавливает таймер и помечает его на удаление.
         * @param [in] id Уникальный идентификатор таймера.
         * @note Потокобезопасен; фиксирует момент завершения для заморозки `ElapsedTime()`.
         */
        void StopTimer(uint64_t id);

        /**
         * @brief Временно приостанавливает отсчёт времени для таймера.
         * @param [in] id Уникальный идентификатор таймера.
         * @note Потокобезопасен.
         */
        void PauseTimer(uint64_t id);

        /**
         * @brief Возобновляет работу ранее приостановленного таймера.
         * @param [in] id Уникальный идентификатор таймера.
         * @note Потокобезопасен; сдвигает время окончания таймера на длительность паузы и пробуждает фоновый поток.
         */
        void ResumeTimer(uint64_t id);

        /**
         * @brief Перезапускает существующий таймер с новыми временными границами.
         * @param [in] id        Уникальный идентификатор таймера.
         * @param [in] startTime Новое время старта.
         * @param [in] endTime   Новое время завершения.
         * @note Потокобезопасен; сбрасывает флаги паузы/завершения и пробуждает фоновый поток.
         */
        void RestartTimer(uint64_t id, const DateTime& startTime, const DateTime& endTime);


        ///////////////////////////////////////////////////////////////////////
        ///               СОСТОЯНИЕ, ПОИСК, ОЧИСТКА И СТАТИСТИКА            ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Возвращает время, прошедшее с момента активации таймера (за вычетом пауз).
         * @param [in] id Уникальный идентификатор таймера.
         * @return Прошедший интервал `TimeSpan` (или `TimeSpan::Zero`, если таймер не найден или ещё не запускался).
         * @note Потокобезопасен.
         */
        TimeSpan ElapsedTime(uint64_t id) const;

        /**
         * @brief Возвращает время, оставшееся до срабатывания таймера.
         * @param [in] id Уникальный идентификатор таймера.
         * @return Оставшийся интервал `TimeSpan` (или `TimeSpan::Zero`, если таймер завершён, на паузе или не найден).
         * @note Потокобезопасен.
         */
        TimeSpan RemainingTime(uint64_t id) const;

        /**
         * @brief Ищет идентификатор таймера по его текстовому названию.
         * @param [in] title Название таймера.
         * @return Идентификатор первого найденного таймера или `0`, если таймер не найден.
         * @note Потокобезопасен.
         */
        uint64_t FindTimerIdFromTitle(const std::string& title) const;

        /**
         * @brief Удаляет из памяти все завершённые и остановленные таймеры.
         * @return Количество удалённых таймеров.
         * @note Потокобезопасен.
         */
        uint64_t RemoveStopTimers();

        /**
         * @brief Возвращает накопительный счётчик всех созданных в системе таймеров.
         * @return Общее число созданных таймеров.
         * @note Потокобезопасен; счётчик не уменьшается при удалении завершённых таймеров.
         */
        uint64_t TotalTimersCreated() const;
    };
}

#endif // LIBOTHER_THREAD_TIMER_H
