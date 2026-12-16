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

#ifndef LIBOTHER_TIMESPAN_H
#define LIBOTHER_TIMESPAN_H


#include "Define.h"


namespace other::time
{
    /**
     * @class TimeSpan
     * @brief Представляет временной интервал (длительность), измеренный в 100-наносекундных тактах.
     *
     * Поддерживает положительные и отрицательные длительности, арифметические операции с проверкой
     * переполнения, сравнения, фабричные методы `From*`, форматирование и парсинг строк.
     */
    class TimeSpan
    {
    private:
        int64_t _ticks; ///< Внутреннее хранилище длительности в тактах (`1` такт = `100` нс).

    public:
        ///////////////////////////////////////////////////////////////////////
        ///                           КОНСТАНТЫ                             ///
        ///////////////////////////////////////////////////////////////////////

        static const TimeSpan Zero;     ///< Нулевой временной интервал (`0` тиков).
        static const TimeSpan MaxValue; ///< Максимально возможное значение `TimeSpan` (`INT64_MAX` тиков).
        static const TimeSpan MinValue; ///< Минимально возможное значение `TimeSpan` (`INT64_MIN` тиков).


        ///////////////////////////////////////////////////////////////////////
        ///                  КОНСТРУКТОРЫ И ДЕСТРУКТОР                      ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Инициализирует новый экземпляр `TimeSpan` заданным числом 100-наносекундных тактов.
         * @param [in] ticks Интервал времени в тактах (допускаются отрицательные значения; по умолчанию `0`).
         * @note Не выбрасывает исключений, так как любое значение `int64_t` входит в `[MinValue, MaxValue]`.
         */
        explicit TimeSpan(int64_t ticks = 0);

        /**
         * @brief Инициализирует новый экземпляр `TimeSpan` заданным количеством часов, минут и секунд.
         * @param [in] hours   Количество часов (может быть отрицательным).
         * @param [in] minutes Количество минут (может быть отрицательным).
         * @param [in] seconds Количество секунд (может быть отрицательным).
         * @throws std::out_of_range Если итоговая сумма тиков выходит за пределы `[MinValue, MaxValue]`.
         */
        TimeSpan(int hours, int minutes, int seconds);

        /**
         * @brief Инициализирует новый экземпляр `TimeSpan` заданным количеством дней, часов, минут, секунд и миллисекунд.
         * @param [in] days         Количество дней (может быть отрицательным).
         * @param [in] hours        Количество часов (может быть отрицательным).
         * @param [in] minutes      Количество минут (может быть отрицательным).
         * @param [in] seconds      Количество секунд (может быть отрицательным).
         * @param [in] milliseconds Количество миллисекунд (по умолчанию `0`).
         * @throws std::out_of_range Если итоговая сумма тиков выходит за пределы `[MinValue, MaxValue]`.
         */
        TimeSpan(int days, int hours, int minutes, int seconds, int milliseconds = 0);

        /**
         * @brief Конструктор копирования: создаёт точную копию `value`.
         * @param [in] value Исходный объект `TimeSpan`.
         */
        TimeSpan(const TimeSpan& value);

        /**
         * @brief Конструктор перемещения: переносит количество тиков из `value`.
         * @param [in,out] value Перемещаемый объект `TimeSpan`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        TimeSpan(TimeSpan&& value) noexcept;

        /**
         * @brief Деструктор по умолчанию.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        ~TimeSpan() noexcept = default;


        ///////////////////////////////////////////////////////////////////////
        ///                СВОЙСТВА И КОМПОНЕНТЫ ИНТЕРВАЛА                  ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Возвращает общее количество 100-наносекундных тактов интервала.
         * @return Количество тактов (`int64_t`).
         */
        int64_t Ticks() const;

        /**
         * @brief Возвращает целое количество дней в интервале.
         * @return Количество целых дней (со знаком интервала).
         */
        int Days() const;

        /**
         * @brief Возвращает компонент часов интервала.
         * @return Количество целых часов в диапазоне `-23..23`.
         */
        int Hours() const;

        /**
         * @brief Возвращает компонент минут интервала.
         * @return Количество целых минут в диапазоне `-59..59`.
         */
        int Minutes() const;

        /**
         * @brief Возвращает компонент секунд интервала.
         * @return Количество целых секунд в диапазоне `-59..59`.
         */
        int Seconds() const;

        /**
         * @brief Возвращает компонент миллисекунд интервала.
         * @return Количество целых миллисекунд в диапазоне `-999..999`.
         */
        int Milliseconds() const;


        ///////////////////////////////////////////////////////////////////////
        ///                  СУММАРНЫЕ ЗНАЧЕНИЯ (TOTAL*)                    ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Возвращает общую длительность интервала в днях (включая дробную часть).
         * @return Общее количество дней (`double`).
         */
        double TotalDays() const;

        /**
         * @brief Возвращает общую длительность интервала в часах (включая дробную часть).
         * @return Общее количество часов (`double`).
         */
        double TotalHours() const;

        /**
         * @brief Возвращает общую длительность интервала в минутах (включая дробную часть).
         * @return Общее количество минут (`double`).
         */
        double TotalMinutes() const;

        /**
         * @brief Возвращает общую длительность интервала в секундах (включая дробную часть).
         * @return Общее количество секунд (`double`).
         */
        double TotalSeconds() const;

        /**
         * @brief Возвращает общую длительность интервала в миллисекундах (включая дробную часть).
         * @return Общее количество миллисекунд (`double`).
         */
        double TotalMilliseconds() const;


        ///////////////////////////////////////////////////////////////////////
        ///             АРИФМЕТИКА, СРАВНЕНИЕ И ФОРМАТИРОВАНИЕ              ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Складывает текущий интервал с `value`.
         * @param [in] value Прибавляемый интервал `TimeSpan`.
         * @return Новый объект `TimeSpan`, представляющий сумму.
         * @throws std::out_of_range При переполнении 64-битного счётчика тактов.
         */
        TimeSpan Add(const TimeSpan& value) const;

        /**
         * @brief Вычитает интервал `value` из текущего.
         * @param [in] value Вычитаемый интервал `TimeSpan`.
         * @return Новый объект `TimeSpan`, представляющий разность.
         * @throws std::out_of_range При переполнении 64-битного счётчика тактов.
         */
        TimeSpan Subtract(const TimeSpan& value) const;

        /**
         * @brief Возвращает абсолютное значение интервала (модуль длительности).
         * @return Новый объект `TimeSpan` с неотрицательным количеством тиков.
         * @throws std::out_of_range Если текущее значение равно `TimeSpan::MinValue` (непредставимо в знаковом `int64_t`).
         */
        TimeSpan Duration() const;

        /**
         * @brief Возвращает интервал с противоположным знаком (`-Ticks`).
         * @return Новый объект `TimeSpan` с инвертированным знаком.
         * @throws std::out_of_range Если текущее значение равно `TimeSpan::MinValue` (отсутствует положительный эквивалент в доп. коде).
         */
        TimeSpan Negate() const;

        /**
         * @brief Сравнивает текущий интервал с другим объектом `TimeSpan`.
         * @param [in] value Сравниваемый интервал.
         * @return `-1` (меньше), `0` (равны) или `1` (больше).
         */
        int Compare(const TimeSpan& value) const;

        /**
         * @brief Проверяет равенство текущего интервала с `value`.
         * @param [in] value Сравниваемый интервал.
         * @return `true`, если количество тактов совпадает; иначе `false`.
         */
        bool Equals(const TimeSpan& value) const;

        /**
         * @brief Преобразует интервал в стандартное строковое представление.
         * @return Строка в формате `[-][d.]hh:mm:ss[.fff]`.
         */
        std::string ToString() const;

        /**
         * @brief Преобразует интервал в строку по пользовательскому шаблону формата.
         * @param [in] format Строка формата (поддерживаемые токены: `d`, `hh`, `mm`, `ss`, `fff`).
         * @return Отформатированное строковое представление интервала `TimeSpan`.
         */
        std::string ToString(const std::string& format) const;

        /**
         * @brief Возвращает хэш-код экземпляра для использования в `std::unordered_map`.
         * @return Хэш-код на основе количества тактов.
         */
        size_t GetHashCode() const;

        /**
         * @brief Сравнивает два объекта `TimeSpan`.
         * @param [in] t1 Первый интервал.
         * @param [in] t2 Второй интервал.
         * @return `-1` (`t1 < t2`), `0` (`t1 == t2`) или `1` (`t1 > t2`).
         */
        static int Compare(const TimeSpan& t1, const TimeSpan& t2);

        /**
         * @brief Проверяет два объекта `TimeSpan` на равенство.
         * @param [in] t1 Первый интервал.
         * @param [in] t2 Второй интервал.
         * @return `true`, если интервалы равны; иначе `false`.
         */
        static bool Equals(const TimeSpan& t1, const TimeSpan& t2);


        ///////////////////////////////////////////////////////////////////////
        ///                    ФАБРИЧНЫЕ МЕТОДЫ (FROM*)                     ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Создаёт `TimeSpan` из указанного количества дней.
         * @param [in] value Количество дней (целое или дробное).
         * @return Интервал `TimeSpan`.
         * @throws std::out_of_range Если `value` равно `NaN`/`Inf` или выходит за пределы `TimeSpan`.
         */
        static TimeSpan FromDays(double value);

        /**
         * @brief Создаёт `TimeSpan` из указанного количества часов.
         * @param [in] value Количество часов (целое или дробное).
         * @return Интервал `TimeSpan`.
         * @throws std::out_of_range Если `value` равно `NaN`/`Inf` или выходит за пределы `TimeSpan`.
         */
        static TimeSpan FromHours(double value);

        /**
         * @brief Создаёт `TimeSpan` из указанного количества минут.
         * @param [in] value Количество минут (целое или дробное).
         * @return Интервал `TimeSpan`.
         * @throws std::out_of_range Если `value` равно `NaN`/`Inf` или выходит за пределы `TimeSpan`.
         */
        static TimeSpan FromMinutes(double value);

        /**
         * @brief Создаёт `TimeSpan` из указанного количества секунд.
         * @param [in] value Количество секунд (целое или дробное).
         * @return Интервал `TimeSpan`.
         * @throws std::out_of_range Если `value` равно `NaN`/`Inf` или выходит за пределы `TimeSpan`.
         */
        static TimeSpan FromSeconds(double value);

        /**
         * @brief Создаёт `TimeSpan` из указанного количества миллисекунд.
         * @param [in] value Количество миллисекунд (целое или дробное).
         * @return Интервал `TimeSpan`.
         * @throws std::out_of_range Если `value` равно `NaN`/`Inf` или выходит за пределы `TimeSpan`.
         */
        static TimeSpan FromMilliseconds(double value);

        /**
         * @brief Создаёт `TimeSpan` из указанного количества тактов (`1` такт = `100` нс).
         * @param [in] ticks Количество тактов.
         * @return Интервал `TimeSpan`.
         */
        static TimeSpan FromTicks(int64_t ticks);


        ///////////////////////////////////////////////////////////////////////
        ///                        ПАРСИНГ ИЗ СТРОКИ                        ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Преобразует строковое представление интервала времени в `TimeSpan`.
         * @param [in] input Входная строка (например, `"10.13:23:45.500"` или `"13:23:45"`).
         * @return Распознанный объект `TimeSpan`.
         * @throws std::invalid_argument Если формат строки неверен или значение переполняет `TimeSpan`.
         */
        static TimeSpan Parse(const std::string& input);

        /**
         * @brief Пытается преобразовать строку в `TimeSpan` без выбрасывания исключений формата.
         * @param [in]  input  Входная строка.
         * @param [out] result Выходной объект для записи результата.
         * @return `true`, если преобразование успешно; иначе `false`.
         */
        static bool TryParse(const std::string& input, TimeSpan& result);

        /**
         * @brief Преобразует строку в `TimeSpan` строго по заданному шаблону формата.
         * @param [in] input  Входная строка.
         * @param [in] format Строка требуемого формата (например, `"hh:mm:ss"`).
         * @return Распознанный объект `TimeSpan`.
         * @throws std::invalid_argument Если строка не соответствует заданному формату.
         */
        static TimeSpan ParseExact(const std::string& input, const std::string& format);

        /**
         * @brief Преобразует строку в `TimeSpan`, используя первый подошедший шаблон из списка форматов.
         * @param [in] input   Входная строка.
         * @param [in] formats Вектор допустимых строк-форматов (например, `{"hh:mm:ss", "d.hh:mm"}`).
         * @return Распознанный объект `TimeSpan`.
         * @throws std::invalid_argument Если строка не соответствует ни одному из форматов.
         */
        static TimeSpan ParseExact(const std::string& input, const std::vector<std::string>& formats);

        /**
         * @brief Пытается преобразовать строку в `TimeSpan` строго по заданному формату без выбрасывания исключений.
         * @param [in]  input  Входная строка.
         * @param [in]  format Строка формата (например, `"hh:mm:ss"`).
         * @param [out] result Выходной объект для записи результата.
         * @return `true`, если преобразование прошло успешно; иначе `false`.
         */
        static bool TryParseExact(const std::string& input, const std::string& format, TimeSpan& result);

        /**
         * @brief Пытается преобразовать строку в `TimeSpan`, перебирая список допустимых форматов.
         * @param [in]  input   Входная строка.
         * @param [in]  formats Вектор допустимых строк-форматов.
         * @param [out] result  Выходной объект для записи результата при успехе.
         * @return `true`, если строка подошла хотя бы к одному формату; иначе `false`.
         */
        static bool TryParseExact(const std::string& input, const std::vector<std::string>& formats, TimeSpan& result);


        ///////////////////////////////////////////////////////////////////////
        ///                      ОПЕРАТОРЫ СРАВНЕНИЯ                        ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Проверяет равенство двух интервалов.
         * @param [in] value Правый операнд сравнения.
         * @return `true`, если количество тактов совпадает; иначе `false`.
         */
        bool operator==(const TimeSpan& value) const;

        /**
         * @brief Проверяет неравенство двух интервалов.
         * @param [in] value Правый операнд сравнения.
         * @return `true`, если количество тактов различается; иначе `false`.
         */
        bool operator!=(const TimeSpan& value) const;

        /**
         * @brief Проверяет, меньше ли текущий интервал значения `value`.
         * @param [in] value Правый операнд сравнения.
         * @return `true`, если `_ticks < value._ticks`; иначе `false`.
         */
        bool operator<(const TimeSpan& value) const;

        /**
         * @brief Проверяет, больше ли текущий интервал значения `value`.
         * @param [in] value Правый операнд сравнения.
         * @return `true`, если `_ticks > value._ticks`; иначе `false`.
         */
        bool operator>(const TimeSpan& value) const;

        /**
         * @brief Проверяет, меньше ли или равен текущий интервал значению `value`.
         * @param [in] value Правый операнд сравнения.
         * @return `true`, если `_ticks <= value._ticks`; иначе `false`.
         */
        bool operator<=(const TimeSpan& value) const;

        /**
         * @brief Проверяет, больше ли или равен текущий интервал значению `value`.
         * @param [in] value Правый операнд сравнения.
         * @return `true`, если `_ticks >= value._ticks`; иначе `false`.
         */
        bool operator>=(const TimeSpan& value) const;


        ///////////////////////////////////////////////////////////////////////
        ///                    АРИФМЕТИЧЕСКИЕ ОПЕРАТОРЫ                     ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Возвращает сумму текущего интервала и `value`.
         * @param [in] value Прибавляемый интервал `TimeSpan`.
         * @return Новый объект `TimeSpan`.
         * @throws std::out_of_range При переполнении 64-битного счётчика тактов.
         */
        TimeSpan operator+(const TimeSpan& value) const;

        /**
         * @brief Возвращает разность текущего интервала и `value`.
         * @param [in] value Вычитаемый интервал `TimeSpan`.
         * @return Новый объект `TimeSpan`.
         * @throws std::out_of_range При переполнении 64-битного счётчика тактов.
         */
        TimeSpan operator-(const TimeSpan& value) const;


        ///////////////////////////////////////////////////////////////////////
        ///           АРИФМЕТИЧЕСКИЕ ОПЕРАТОРЫ С ПРИСВАИВАНИЕМ              ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Прибавляет интервал `value` к текущему экземпляру.
         * @param [in] value Прибавляемый интервал `TimeSpan`.
         * @return Ссылка на `*this`.
         * @throws std::out_of_range При переполнении 64-битного счётчика тактов.
         */
        TimeSpan& operator+=(const TimeSpan& value);

        /**
         * @brief Вычитает интервал `value` из текущего экземпляра.
         * @param [in] value Вычитаемый интервал `TimeSpan`.
         * @return Ссылка на `*this`.
         * @throws std::out_of_range При переполнении 64-битного счётчика тактов.
         */
        TimeSpan& operator-=(const TimeSpan& value);

        /**
         * @brief Оператор копирующего присваивания.
         * @param [in] value Исходный объект `TimeSpan`.
         * @return Ссылка на `*this`.
         */
        TimeSpan& operator=(const TimeSpan& value);

        /**
         * @brief Оператор перемещающего присваивания.
         * @param [in,out] value Перемещаемый объект `TimeSpan`.
         * @return Ссылка на `*this`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        TimeSpan& operator=(TimeSpan&& value) noexcept;


        ///////////////////////////////////////////////////////////////////////
        ///                   ПОТОКОВЫЕ ОПЕРАТОРЫ (<< / >>)                 ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Записывает текстовое представление интервала в поток вывода.
         * @param [in,out] os Ссылка на поток вывода (`std::cout`, `std::ofstream` и т.д.).
         * @param [in]     ts Объект `TimeSpan` для вывода.
         * @return Ссылка на поток вывода `os` для цепочки вызовов.
         */
        friend std::ostream& operator<<(std::ostream& os, const TimeSpan& ts);

        /**
         * @brief Читает текстовое представление интервала из потока ввода.
         * @param [in,out] is Ссылка на поток ввода (`std::cin`, `std::istringstream` и т.д.).
         * @param [out]    ts Целевой объект `TimeSpan` для записи результата.
         * @return Ссылка на поток ввода `is`.
         * @note При ошибке разбора устанавливает флаг `std::ios::failbit` в потоке `is`.
         */
        friend std::istream& operator>>(std::istream& is, TimeSpan& ts);

        ///////////////////////////////////////////////////////////////////////
        ///                         ОТЛАДОЧНЫЙ ДАМП                         ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Формирует подробный текстовый дамп состояния объекта.
         * @return Строка с диагностическим дампом всех параметров и полей объекта.
         * @throws std::bad_alloc При нехватке памяти.
         */
        std::string Dump() const;
    };
}

#endif // LIBOTHER_TIMESPAN_H
