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

#ifndef LIBOTHER_INTERVALTIMER_H
#define LIBOTHER_INTERVALTIMER_H


#include "TimeSpan.h"


namespace other::time::timer
{
    /**
     * @class IntervalTimer
     * @brief Класс для отсчёта повторяющихся временных интервалов с аккумулятором времени.
     *
     * Реализует механизм «аккумулятора времени»: при сбросе из накопленного времени вычитается
     * длительность периода, а не выполняется обнуление. Это устраняет накопление погрешности
     * (дрейфа времени) при регулярном выполнении периодических задач.
     *
     * **Потокобезопасность:**
     * Класс не использует внутренние блокировки; синхронизацию при доступе из нескольких потоков
     * обеспечивает вызывающий код.
     */
    class IntervalTimer
    {
    private:
        TimeSpan _interval; ///< Длительность одного периода срабатывания.
        TimeSpan _currents; ///< Текущее накопленное время (аккумулятор).

    public:
        ///////////////////////////////////////////////////////////////////////
        ///                  КОНСТРУКТОРЫ И ДЕСТРУКТОР                      ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Создаёт интервальный таймер с заданной длительностью периода.
         * @param [in] interval Длительность интервала (по умолчанию `TimeSpan::Zero`; отрицательные значения приводятся к `0`).
         * @note Начальное накопленное время устанавливается в `TimeSpan::Zero`.
         */
        explicit IntervalTimer(const TimeSpan& interval = TimeSpan::Zero)
            : _interval(interval < TimeSpan::Zero ? TimeSpan::Zero : interval)
            , _currents(TimeSpan::Zero)
        {
        }

        /**
         * @brief Деструктор по умолчанию.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        ~IntervalTimer() noexcept = default;


        ///////////////////////////////////////////////////////////////////////
        ///              ОБНОВЛЕНИЕ И СРАБАТЫВАНИЕ ТАЙМЕРА                  ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Накапливает прошедшее время в аккумуляторе таймера.
         * @param [in] diff Разница во времени с момента последнего обновления (Delta Time).
         * @throws std::out_of_range Если сложение `_currents + diff` выходит за пределы `TimeSpan`.
         * @note Если итоговое накопленное время становится отрицательным, оно ограничивается значением `TimeSpan::Zero`.
         */
        void Update(const TimeSpan& diff)
        {
            _currents += diff;
            if (_currents < TimeSpan::Zero)
                _currents = TimeSpan::Zero;
        }

        /**
         * @brief Проверяет, прошёл ли заданный интервал срабатывания.
         * @return `true`, если задан положительный интервал (`_interval > TimeSpan::Zero`) и `_currents >= _interval`; иначе `false`.
         * @note Не изменяет состояние таймера.
         */
        bool IsPassed() const
        {
            return _interval > TimeSpan::Zero && _currents >= _interval;
        }

        /**
         * @brief Сбрасывает таймер, вычитая длительность одного интервала из накопленного времени.
         * @note Вычитание вместо обнуления сохраняет избыточный остаток времени для следующего цикла,
         *       предотвращая дрейф периода. Ничего не делает, если интервал не задан или ещё не пройден.
         */
        void Reset()
        {
            if (_interval > TimeSpan::Zero && _currents >= _interval)
                _currents -= _interval;
        }

        /**
         * @brief Комбинированный метод: проверяет готовность интервала и при срабатывании сразу вызывает `Reset()`.
         * @return `true`, если интервал пройден и таймер был сброшен; иначе `false`.
         * @note Удобен для использования в условии игрового или серверного цикла: `if (timer.IsTicks()) { ... }`.
         */
        bool IsTicks()
        {
            if (IsPassed())
            {
                Reset();
                return true;
            }
            return false;
        }


        ///////////////////////////////////////////////////////////////////////
        ///            ПРОГРЕСС, СВОЙСТВА И НАСТРОЙКА ИНТЕРВАЛА             ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Возвращает нормализованный прогресс текущего интервала в диапазоне `[0.0, 1.0]`.
         * @return Значение от `0.0` до `1.0` (`0.0`, если интервал `<= 0`).
         * @note Не изменяет состояние таймера.
         */
        double Progress() const
        {
            if (_interval.Ticks() <= 0)
                return 0.0;

            double ratio = static_cast<double>(_currents.Ticks()) / static_cast<double>(_interval.Ticks());
            return std::clamp(ratio, 0.0, 1.0);
        }

        /**
         * @brief Возвращает текущую настроенную длительность интервала срабатывания.
         * @return Константная ссылка на длительность интервала `TimeSpan`.
         * @note Не изменяет состояние таймера.
         */
        const TimeSpan& Interval() const
        {
            return _interval;
        }

        /**
         * @brief Устанавливает новую длительность периода срабатывания.
         * @param [in] interval Новая длительность периода (отрицательные значения приводятся к `TimeSpan::Zero`).
         * @note Текущее накопленное время `_currents` при этом не сбрасывается.
         */
        void SetInterval(const TimeSpan& interval)
        {
            _interval = (interval < TimeSpan::Zero) ? TimeSpan::Zero : interval;
        }

        /**
         * @brief Возвращает текущее накопленное время в аккумуляторе.
         * @return Константная ссылка на накопленный `TimeSpan`.
         * @note Не изменяет состояние таймера.
         */
        const TimeSpan& Currents() const
        {
            return _currents;
        }

        /**
         * @brief Принудительно задаёт накопленное значение таймера.
         * @param [in] current Новое значение аккумулятора времени (отрицательные значения приводятся к `TimeSpan::Zero`).
         * @note Позволяет вручную сбросить аккумулятор (`SetCurrents(TimeSpan::Zero)`) или сместить фазу таймера.
         */
        void SetCurrents(const TimeSpan& current)
        {
            _currents = (current < TimeSpan::Zero) ? TimeSpan::Zero : current;
        }


        ///////////////////////////////////////////////////////////////////////
        ///                         ОТЛАДОЧНЫЙ ДАМП                         ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Формирует подробный текстовый дамп состояния `IntervalTimer`.
         * @return Строка с диагностическим дампом интервала, аккумулятора и прогресса.
         * @throws std::bad_alloc При нехватке памяти.
         */
        std::string Dump() const
        {
            std::ostringstream stream;
            stream << "=== IntervalTimer Dump ===\n";
            stream << "Interval : " << _interval.ToString() << " (" << _interval.Ticks() << " ticks)\n";
            stream << "Currents : " << _currents.ToString() << " (" << _currents.Ticks() << " ticks)\n";
            stream << "Progress : " << std::fixed << std::setprecision(2) << (Progress() * 100.0) << "%\n";
            stream << "Passed   : " << (IsPassed() ? "true" : "false") << '\n';
            return stream.str();
        }
    };
}

#endif // LIBOTHER_INTERVALTIMER_H
