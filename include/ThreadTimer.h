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
     * @brief Потокобезопасный контроллер для управления таймерами.
     * Обеспечивает выполнение таймеров в отдельном фоновом потоке, защиту данных
     * через мьютексы и эффективное ожидание через condition_variable.
     */
    class ThreadTimer
    {
    private:
        mutable std::mutex      _mutex;          ///< Мьютекс для синхронизации доступа к данным класса `Timer`.
        std::shared_ptr<Timer>  _timer;          ///< Указатель на ядро логики таймеров (всегда не `nullptr`).
        std::condition_variable _cond_v;         ///< Условная переменная для паузы и немедленного пробуждения потока.
        std::thread             _thread;         ///< Фоновый рабочий поток обработки таймеров.
        std::atomic<bool>       _running;        ///< Атомарный флаг жизненного цикла фонового потока.
        uint64_t                _wakeupCounter;  ///< Счётчик событий для немедленного пробуждения `wait_for`.

    public:
	    /**
         * @brief Возвращает глобальный экземпляр контроллера таймеров (синглтон).
         * @return Указатель на единственный экземпляр `ThreadTimer`.
         */
        static ThreadTimer* Instance();

        /**
         * @brief Конструктор контроллера ThreadTimer.
         * Инициализирует контроллер, связывая его с объектом Timer.
         * Если передан nullptr, автоматически создается новый экземпляр Timer.
         * 
         * @param [in] timer: Общий указатель (shared_ptr) на экземпляр класса Timer.
         */
        explicit ThreadTimer(std::shared_ptr<Timer> timer = nullptr);
        
		/**
         * @brief Деструктор класса ThreadTimer.
         * Обеспечивает безопасное завершение фонового потока, автоматически вызывая Stop().
         */
        virtual ~ThreadTimer();
        
		/**
         * @brief Проверяет, запущен ли фоновый поток обработки таймеров.
         * @return `true`, если рабочий поток активен; иначе `false`.
         */
        bool IsRunning() const;
        
		/**
         * @brief Инициализирует фоновый поток с заданной частотой проверки.
         * @param [in] sleepMilliseconds Время максимального ожидания (сна) потока между проверками (`>= 1` мс).
         */
        void Start(int sleepMilliseconds = 100);
        
		/**
         * @brief Безопасно останавливает фоновый поток и дожидается его завершения.
         */
        void Stop();
        
		/**
         * @brief Создаёт новый таймер и регистрирует его в системе (в состоянии паузы).
         * @param [in] startTime Время старта таймера.
         * @param [in] endTime   Время завершения (срабатывания) таймера.
         * @param [in] callable  Обработчик срабатывания (опционально, по умолчанию `nullptr`).
         * @param [in] title     Текстовое название таймера (по умолчанию `"unknown"`).
         * @return Уникальный идентификатор созданного таймера (`id`).
         */
        uint64_t CreateTimer(const DateTime& startTime, const DateTime& endTime, std::shared_ptr<ICallable> callable = nullptr, const std::string& title = "unknown");
        
		/**
         * @brief Активирует таймер (снимает с паузы).
         * @param [in] id Идентификатор таймера.
         */
        void StartTimer(uint64_t id);
        
		/**
         * @brief Принудительно останавливает таймер и помечает его на удаление.
         * @param [in] id Идентификатор таймера.
         */
        void StopTimer(uint64_t id);
        
		/**
         * @brief Временно приостанавливает отсчёт времени для таймера.
         * @param [in] id Идентификатор таймера.
         */
        void PauseTimer(uint64_t id);
        
		/**
         * @brief Возобновляет работу ранее приостановленного таймера.
         * @param [in] id Идентификатор таймера.
         */
        void ResumeTimer(uint64_t id);
        
		/**
         * @brief Перезапускает существующий таймер с новыми временными границами.
         * @param [in] id        Идентификатор таймера.
         * @param [in] startTime Новое время старта.
         * @param [in] endTime   Новое время завершения.
         */
        void RestartTimer(uint64_t id, const DateTime& startTime, const DateTime& endTime);
        
		/**
         * @brief Возвращает время, прошедшее с момента активации таймера.
         * @param [in] id Идентификатор таймера.
         * @return Прошедший интервал `TimeSpan` (или `TimeSpan::Zero`, если таймер не найден).
         */
        TimeSpan ElapsedTime(uint64_t id) const;
        
		/**
         * @brief Возвращает время, оставшееся до срабатывания таймера.
         * @param [in] id Идентификатор таймера.
         * @return Оставшийся интервал `TimeSpan` (или `TimeSpan::Zero`, если таймер завершён или не найден).
         */
        TimeSpan RemainingTime(uint64_t id) const;
        
		/**
         * @brief Ищет идентификатор таймера по его текстовому названию.
         * @param [in] title Название таймера.
         * @return Идентификатор найденного таймера или `0`, если таймер не найден.
         */
        uint64_t FindTimerIdFromTitle(const std::string& title) const;
        
		/**
         * @brief Удаляет из памяти все завершённые и остановленные таймеры.
         * @return Количество удалённых таймеров.
         */
        uint64_t RemoveStopTimers();
        
		/**
         * @brief Возвращает накопительный счётчик всех созданных в системе таймеров.
         * @return Общее число созданных таймеров.
         */
        uint64_t TotalTimersCreated() const;
    };
}

#endif // LIBOTHER_THREAD_TIMER_H
