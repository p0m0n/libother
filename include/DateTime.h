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

#ifndef LIBOTHER_DATETIME_H
#define LIBOTHER_DATETIME_H


#include "Define.h"
#include "TimeSpan.h"


namespace other::time
{
    ///////////////////////////////////////////////////////////////////////////
    ///                 ПЕРЕЧИСЛЕНИЯ ТИПА ВРЕМЕНИ И КАЛЕНДАРЯ               ///
    ///////////////////////////////////////////////////////////////////////////

    /**
     * @enum DateTimeKind
     * @brief Определяет часовой пояс (интерпретацию) значения `DateTime`.
     */
    enum class DateTimeKind
    {
        Unspecified = 1, ///< Неопределённое время (не привязано явно ни к UTC, ни к локальному поясу).
        Utc         = 2, ///< Универсальное координированное время (UTC).
        Local       = 3  ///< Местное системное время текущего компьютера.
    };

    /**
     * @enum DayOfWeek
     * @brief Дни недели по григорианскому календарю.
     */
    enum class DayOfWeek
    {
        Sunday    = 0, ///< Воскресенье.
        Monday    = 1, ///< Понедельник.
        Tuesday   = 2, ///< Вторник.
        Wednesday = 3, ///< Среда.
        Thursday  = 4, ///< Четверг.
        Friday    = 5, ///< Пятница.
        Saturday  = 6  ///< Суббота.
    };

    /**
     * @enum MonthOfYear
     * @brief Месяцы года по григорианскому календарю.
     */
    enum class MonthOfYear
    {
        January   = 1,  ///< Январь.
        February  = 2,  ///< Февраль.
        March     = 3,  ///< Март.
        April     = 4,  ///< Апрель.
        May       = 5,  ///< Май.
        June      = 6,  ///< Июнь.
        July      = 7,  ///< Июль.
        August    = 8,  ///< Август.
        September = 9,  ///< Сентябрь.
        October   = 10, ///< Октябрь.
        November  = 11, ///< Ноябрь.
        December  = 12  ///< Декабрь.
    };


    /**
     * @class DateTime
     * @brief Представляет момент времени, выраженный в виде даты и времени суток.
     *
     * Хранит время в 100-наносекундных интервалах (тиках), прошедших с `00:00:00.0000000`
     * 1 января 0001 года по григорианскому календарю, до `23:59:59.9999999` 31 декабря 9999 года.
     * Поддерживает календарную арифметику, преобразования часовых поясов, форматирование,
     * парсинг и конвертацию в Unix Time, Binary, Windows FILETIME и OLE Automation Date.
     */
    class DateTime
    {
    private:
        int64_t      _ticks; ///< 100-наносекундные интервалы с 01.01.0001.
        DateTimeKind _kind;  ///< Тип времени (`UTC` / `Local` / `Unspecified`).

    public:
        ///////////////////////////////////////////////////////////////////////
        ///                           КОНСТАНТЫ                             ///
        ///////////////////////////////////////////////////////////////////////

        static const DateTime Zero;     ///< Нулевое значение (`0` тиков).
        static const DateTime MinValue; ///< Минимально возможное значение `DateTime` (`00:00:00.0000000`, 1 января 0001).
        static const DateTime MaxValue; ///< Максимально возможное значение `DateTime` (`23:59:59.9999999`, 31 декабря 9999).


        ///////////////////////////////////////////////////////////////////////
        ///                  КОНСТРУКТОРЫ И ДЕСТРУКТОР                      ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Инициализирует новый экземпляр `DateTime` заданным количеством тиков и типом времени.
         * @param [in] ticks Количество 100-наносекундных тиков с `00:00:00 01.01.0001` (в диапазоне `[MinValue, MaxValue]`).
         * @param [in] kind  Тип времени (`Local`, `Utc` или `Unspecified`).
         * @throws std::out_of_range Если `ticks` меньше `MinValue` или больше `MaxValue`.
         * @note Каждый тик равен `100` наносекундам (`10 000 000` тиков в секунде).
         */
        explicit DateTime(int64_t ticks = 0, const DateTimeKind& kind = DateTimeKind::Unspecified);

        /**
         * @brief Инициализирует новый экземпляр `DateTime` заданными годом, месяцем и днём.
         * @param [in] year  Год (от `1` до `9999`).
         * @param [in] month Месяц (от `1` до `12`).
         * @param [in] day   День (от `1` до количества дней в указанном месяце и году).
         * @throws std::out_of_range Если `year`, `month` или `day` выходят за допустимый диапазон.
         * @note Время суток устанавливается в `00:00:00.000`, а тип времени — в `DateTimeKind::Unspecified`.
         */
        DateTime(int year, int month, int day);

        /**
         * @brief Инициализирует новый экземпляр `DateTime` заданными компонентами даты, времени и типом времени.
         * @param [in] year        Год (от `1` до `9999`).
         * @param [in] month       Месяц (от `1` до `12`).
         * @param [in] day         День (от `1` до количества дней в конкретном месяце и году).
         * @param [in] hour        Часы (от `0` до `23`).
         * @param [in] minute      Минуты (от `0` до `59`).
         * @param [in] second      Секунды (от `0` до `59`).
         * @param [in] millisecond Миллисекунды (от `0` до `999`, по умолчанию `0`).
         * @param [in] kind        Тип времени (`Utc`, `Local` или `Unspecified`).
         * @throws std::out_of_range Если любой из компонентов даты или времени выходит за допустимый диапазон.
         * @note Учитывает високосные годы по григорианскому календарю.
         */
        DateTime(int year, int month, int day, int hour, int minute, int second, int millisecond = 0, const DateTimeKind& kind = DateTimeKind::Unspecified);

        /**
         * @brief Конструктор копирования: создаёт точную копию `value`.
         * @param [in] value Исходный объект `DateTime`.
         */
        DateTime(const DateTime& value);

        /**
         * @brief Конструктор перемещения: переносит значения тиков и типа времени из `value`.
         * @param [in,out] value Перемещаемый объект `DateTime`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        DateTime(DateTime&& value) noexcept;

        /**
         * @brief Деструктор по умолчанию.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        ~DateTime() noexcept = default;


        ///////////////////////////////////////////////////////////////////////
        ///                         ТЕКУЩЕЕ ВРЕМЯ                           ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Возвращает текущую локальную дату и время компьютера (`DateTimeKind::Local`).
         * @return Объект `DateTime` с текущим местным временем системы.
         * @note Получает текущее UTC-время и преобразует его с учётом системного часового пояса и DST.
         */
        static DateTime Now();

        /**
         * @brief Возвращает текущую дату и время в формате UTC (`DateTimeKind::Utc`).
         * @return Объект `DateTime` с текущим универсальным временем.
         * @note Использует `std::chrono::system_clock` с пересчётом от эпохи Unix (1970) к эпохе `0001`.
         */
        static DateTime UtcNow();

        /**
         * @brief Возвращает текущую локальную дату с временем `00:00:00` (`DateTimeKind::Local`).
         * @return Объект `DateTime`, представляющий начало текущих суток.
         * @note Эквивалентен вызову `DateTime::Now().Date()`.
         */
        static DateTime Today();


        ///////////////////////////////////////////////////////////////////////
        ///             СВОЙСТВА И КОМПОНЕНТЫ ДАТЫ И ВРЕМЕНИ                ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Возвращает общее количество 100-наносекундных тиков с `00:00:00 01.01.0001`.
         * @return Количество тиков (`int64_t`).
         */
        int64_t Ticks() const;

        /**
         * @brief Возвращает тип времени (`Local`, `Utc` или `Unspecified`).
         * @return Значение перечисления `DateTimeKind`.
         */
        DateTimeKind Kind() const;

        /**
         * @brief Возвращает компонент года.
         * @return Год в диапазоне `1..9999`.
         */
        int Year() const;

        /**
         * @brief Возвращает компонент месяца.
         * @return Месяц в диапазоне `1..12`.
         */
        int Month() const;

        /**
         * @brief Возвращает компонент дня месяца.
         * @return День в диапазоне `1..31`.
         */
        int Day() const;

        /**
         * @brief Возвращает компонент часов.
         * @return Часы в диапазоне `0..23`.
         */
        int Hour() const;

        /**
         * @brief Возвращает компонент минут.
         * @return Минуты в диапазоне `0..59`.
         */
        int Minute() const;

        /**
         * @brief Возвращает компонент секунд.
         * @return Секунды в диапазоне `0..59`.
         */
        int Second() const;

        /**
         * @brief Возвращает компонент миллисекунд.
         * @return Миллисекунды в диапазоне `0..999`.
         */
        int Millisecond() const;

        /**
         * @brief Возвращает день недели для текущей даты.
         * @return Значение перечисления `DayOfWeek` (`Sunday..Saturday`).
         */
        DayOfWeek GetDayOfWeek() const;

        /**
         * @brief Возвращает порядковый номер дня в году.
         * @return Целое число в диапазоне `1..366`.
         */
        int DayOfYear() const;

        /**
         * @brief Возвращает месяц года в виде перечисления `MonthOfYear`.
         * @return Значение перечисления `MonthOfYear` (`January..December`).
         */
        MonthOfYear GetMonthOfYear() const;

        /**
         * @brief Возвращает новый объект `DateTime` с той же датой и обнулённым временем (`00:00:00`).
         * @return Объект `DateTime` с тем же `Kind` и временем, установленным на полночь.
         * @note Сохраняет исходное значение `DateTimeKind`.
         */
        DateTime Date() const;

        /**
         * @brief Возвращает время суток, прошедшее с начала текущего дня.
         * @return Объект `TimeSpan`, представляющий дробную часть суток (`00:00:00..23:59:59.9999999`).
         */
        TimeSpan TimeOfDay() const;


        ///////////////////////////////////////////////////////////////////////
        ///                   АРИФМЕТИКА (ADD / SUBTRACT)                   ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Прибавляет указанный временной интервал `TimeSpan` к текущему экземпляру.
         * @param [in] value Добавляемый интервал `TimeSpan` (может быть отрицательным).
         * @return Новый объект `DateTime` с тем же `Kind`.
         * @throws std::out_of_range Если результирующее значение меньше `MinValue` или больше `MaxValue`.
         */
        DateTime Add(const TimeSpan& value) const;

        /**
         * @brief Прибавляет указанное количество дней (целое или дробное) к текущей дате.
         * @param [in] value Количество дней (например, `1.5` добавит 1 день и 12 часов).
         * @return Новый объект `DateTime` с тем же `Kind`.
         * @throws std::out_of_range Если `value` равно `NaN`/`Inf` либо результат выходит за пределы `[MinValue, MaxValue]`.
         */
        DateTime AddDays(double value) const;

        /**
         * @brief Прибавляет указанное количество часов (целое или дробное) к текущей дате.
         * @param [in] value Количество часов (например, `2.5` добавит 2 часа и 30 минут).
         * @return Новый объект `DateTime` с тем же `Kind`.
         * @throws std::out_of_range Если `value` равно `NaN`/`Inf` либо результат выходит за пределы `[MinValue, MaxValue]`.
         */
        DateTime AddHours(double value) const;

        /**
         * @brief Прибавляет указанное количество минут (целое или дробное) к текущей дате.
         * @param [in] value Количество минут (например, `1.25` добавит 1 минуту и 15 секунд).
         * @return Новый объект `DateTime` с тем же `Kind`.
         * @throws std::out_of_range Если `value` равно `NaN`/`Inf` либо результат выходит за пределы `[MinValue, MaxValue]`.
         */
        DateTime AddMinutes(double value) const;

        /**
         * @brief Прибавляет указанное количество секунд (целое или дробное) к текущей дате.
         * @param [in] value Количество секунд (например, `0.5` добавит 500 миллисекунд).
         * @return Новый объект `DateTime` с тем же `Kind`.
         * @throws std::out_of_range Если `value` равно `NaN`/`Inf` либо результат выходит за пределы `[MinValue, MaxValue]`.
         */
        DateTime AddSeconds(double value) const;

        /**
         * @brief Прибавляет указанное количество миллисекунд (целое или дробное) к текущей дате.
         * @param [in] value Количество миллисекунд (например, `1.5` добавит 1 мс и 5000 тиков).
         * @return Новый объект `DateTime` с тем же `Kind`.
         * @throws std::out_of_range Если `value` равно `NaN`/`Inf` либо результат выходит за пределы `[MinValue, MaxValue]`.
         */
        DateTime AddMilliseconds(double value) const;

        /**
         * @brief Прибавляет указанное количество 100-наносекундных тиков к текущей дате.
         * @param [in] value Количество тиков (может быть положительным или отрицательным).
         * @return Новый объект `DateTime` с тем же `Kind`.
         * @throws std::out_of_range Если результат меньше `MinValue` или больше `MaxValue`.
         * @note Наиболее точный и быстрый метод сдвига времени без промежуточных преобразований `double`.
         */
        DateTime AddTicks(int64_t value) const;

        /**
         * @brief Прибавляет указанное количество календарных месяцев к текущей дате.
         * @param [in] months Количество месяцев (в диапазоне `[-120000, 120000]`).
         * @return Новый объект `DateTime` с тем же `Kind`.
         * @throws std::out_of_range Если `months` вне допустимого диапазона либо итоговый год выходит за пределы `1..9999`.
         * @note Если текущий день превышает число дней в целевом месяце, он прижимается к последнему дню целевого месяца (например, `31.08 + 6 мес. = 28/29.02`).
         */
        DateTime AddMonths(int months) const;

        /**
         * @brief Прибавляет указанное количество календарных лет к текущей дате.
         * @param [in] years Количество лет (в диапазоне `[-10000, 10000]`).
         * @return Новый объект `DateTime` с тем же `Kind`.
         * @throws std::out_of_range Если `years` вне допустимого диапазона либо итоговый год выходит за пределы `1..9999`.
         * @note При переходе с `29 февраля` високосного года в невисокосный год результатом становится `28 февраля`.
         */
        DateTime AddYears(int years) const;

        /**
         * @brief Вычитает указанный временной интервал `TimeSpan` из текущего экземпляра.
         * @param [in] value Вычитаемый интервал `TimeSpan`.
         * @return Новый объект `DateTime` с тем же `Kind`.
         * @throws std::out_of_range Если результирующее значение меньше `MinValue` или больше `MaxValue`.
         */
        DateTime Subtract(const TimeSpan& value) const;

        /**
         * @brief Вычисляет временной интервал между текущей и указанной датой (`*this - value`).
         * @param [in] value Вычитаемая дата `DateTime`.
         * @return Объект `TimeSpan`, представляющий разницу во времени.
         */
        TimeSpan Subtract(const DateTime& value) const;


        ///////////////////////////////////////////////////////////////////////
        ///             ЧАСОВЫЕ ПОЯСА, СРАВНЕНИЕ И КАЛЕНДАРЬ                ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Преобразует текущий экземпляр `DateTime` в местное время (`DateTimeKind::Local`).
         * @return Объект `DateTime` с типом `Local`.
         * @throws std::out_of_range Если дата выходит за пределы системного `std::time_t` либо итоговое значение вне `[MinValue, MaxValue]`.
         * @note Если объект уже имеет тип `Local`, возвращается его копия без пересчёта.
         */
        DateTime ToLocalTime() const;

        /**
         * @brief Преобразует текущий экземпляр `DateTime` в универсальное координированное время (`DateTimeKind::Utc`).
         * @return Объект `DateTime` с типом `Utc`.
         * @throws std::out_of_range Если дата выходит за пределы системного `std::time_t` либо итоговое значение вне `[MinValue, MaxValue]`.
         * @note Если объект уже имеет тип `Utc`, возвращается его копия без пересчёта.
         */
        DateTime ToUniversalTime() const;

        /**
         * @brief Сравнивает текущий экземпляр с другим объектом `DateTime` по количеству тиков.
         * @param [in] value Сравниваемый объект `DateTime`.
         * @return `1`, если текущий объект позже; `-1`, если раньше; `0`, если равны.
         * @note Сравнение выполняется строго по `_ticks`, поле `DateTimeKind` не учитывается.
         */
        int Compare(const DateTime& value) const;

        /**
         * @brief Проверяет равенство текущего экземпляра с другим объектом `DateTime`.
         * @param [in] value Сравниваемый объект `DateTime`.
         * @return `true`, если количество тиков совпадает; иначе `false`.
         */
        bool Equals(const DateTime& value) const;

        /**
         * @brief Возвращает хэш-код текущего экземпляра для использования в хэш-контейнерах (`std::unordered_map`).
         * @return Хэш-код на основе общего количества тиков.
         */
        size_t GetHashCode() const;

        /**
         * @brief Определяет, действует ли летнее время (DST) для данного момента в текущем часовом поясе.
         * @return `true`, если летнее время активно; иначе `false`.
         * @note Для дат со значением `DateTimeKind::Utc` всегда возвращает `false`.
         */
        bool IsDaylightSavingTime() const;

        /**
         * @brief Возвращает количество дней в указанном месяце указанного года.
         * @param [in] year  Год (от `1` до `9999`).
         * @param [in] month Месяц (от `1` до `12`).
         * @return Количество дней (`28`, `29`, `30` или `31`; `0` при некорректном месяце).
         * @note Учитывает високосные годы для февраля.
         */
        static int DaysInMonth(int year, int month);

        /**
         * @brief Определяет, является ли указанный год високосным по григорианскому календарю.
         * @param [in] year Проверяемый год.
         * @return `true`, если год високосный; иначе `false`.
         */
        static bool IsLeapYear(int year);

        /**
         * @brief Сравнивает два экземпляра `DateTime` по количеству тиков.
         * @param [in] t1 Первый сравниваемый объект.
         * @param [in] t2 Второй сравниваемый объект.
         * @return `1`, если `t1 > t2`; `-1`, если `t1 < t2`; `0`, если они равны.
         */
        static int Compare(const DateTime& t1, const DateTime& t2);

        /**
         * @brief Проверяет, представляют ли два экземпляра `DateTime` один и тот же момент времени.
         * @param [in] t1 Первый сравниваемый объект.
         * @param [in] t2 Второй сравниваемый объект.
         * @return `true`, если количество тиков совпадает; иначе `false`.
         */
        static bool Equals(const DateTime& t1, const DateTime& t2);

        /**
         * @brief Создаёт новый объект `DateTime` с теми же тиками, что и у `value`, но с новым `DateTimeKind`.
         * @param [in] value Исходная дата.
         * @param [in] kind  Новый тип времени (`Local`, `Utc` или `Unspecified`).
         * @return Новый экземпляр `DateTime` с обновлённым флагом `Kind`.
         * @throws std::out_of_range Если тики исходного объекта выходят за пределы `[MinValue, MaxValue]`.
         * @note Значение `_ticks` не пересчитывается и не смещается на часовой пояс.
         */
        static DateTime SpecifyKind(const DateTime& value, const DateTimeKind& kind);


        ///////////////////////////////////////////////////////////////////////
        ///                     ФОРМАТИРОВАНИЕ В СТРОКУ                     ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Преобразует объект `DateTime` в строковое представление по стандартному или пользовательскому формату.
         *
         * ### Стандартные форматы (Standard Format Strings):
         * |  Символ |             Описание         |  Пример (на 12.01.2026 19:24:08)   |
         * |:-------:|:-----------------------------|:-----------------------------------|
         * |  **d**  |           Короткая дата      | 12.01.2026                         |
         * |  **D**  |            Полная дата       | Monday, 12 January 2026            |
         * |  **t**  |          Короткое время      | 19:24                              |
         * |  **T**  |            Полное время      | 19:24:08                           |
         * |  **g**  |            Общий (short)     | 12.01.2026 19:24                   |
         * |  **G**  |            Общий (long)      | 12.01.2026 19:24:08 (по умолчанию) |
         * |  **f**  | Полная дата + короткое время | Monday, 12 January 2026 19:24      |
         * |  **F**  | Полная дата + долгое время   | Monday, 12 January 2026 19:24:08   |
         * | **M/m** |            День и месяц      | 12 January                         |
         * | **Y/y** |             Месяц и год      | January 2026                       |
         *
         * ### Технические форматы (ISO / RFC):
         * - `'s'` (Sortable): ISO 8601 (`2026-01-12T19:24:08`).
         * - `'u'` (Universal): Универсальный формат в UTC (`2026-01-12 19:24:08Z`).
         * - `'R'` / `'r'` (RFC1123): HTTP-заголовки, всегда на английском (`Mon, 12 Jan 2026 19:24:08 GMT`).
         *
         * ### Пользовательские токены (Custom Format Strings):
         * `yyyy`, `yy`, `MMMM`, `MMM`, `MM`, `dddd`, `ddd`, `dd`, `HH`, `mm`, `ss`.
         *
         * @param [in] format Строка формата или одиночный спецификатор (по умолчанию `"G"`).
         * @return Сформированная строка даты и времени.
         */
        std::string ToString(const std::string& format = "G") const;

        /**
         * @brief Возвращает список всех строковых представлений текущего момента во всех стандартных форматах.
         * @return Вектор строк с отформатированными представлениями даты и времени.
         */
        std::vector<std::string> DateTimeFormats() const;

        /**
         * @brief Возвращает строку с датой в коротком формате `"dd.MM.yyyy"`.
         * @return Короткое строковое представление даты.
         */
        std::string ToShortDateString() const;

        /**
         * @brief Возвращает строку с полным названием дня недели, числом, названием месяца и годом.
         * @return Длинное строковое представление даты (например, `"Thursday, 25 December 2025"`).
         */
        std::string ToLongDateString() const;

        /**
         * @brief Возвращает строку со временем в коротком 24-часовом формате `"HH:mm"`.
         * @return Короткое строковое представление времени.
         */
        std::string ToShortTimeString() const;

        /**
         * @brief Возвращает строку со временем в полном 24-часовом формате `"HH:mm:ss"`.
         * @return Полное строковое представление времени.
         */
        std::string ToLongTimeString() const;


        ///////////////////////////////////////////////////////////////////////
        ///                        ПАРСИНГ ИЗ СТРОКИ                        ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Преобразует строковое представление даты и времени в `DateTime`.
         * @param [in] input Входная строка (форматы `DD.MM.YYYY HH:mm:ss`, ISO 8601, RFC1123 и др.).
         * @return Распознанный объект `DateTime`.
         * @throws std::invalid_argument Если строка не является допустимым представлением даты/времени.
         */
        static DateTime Parse(const std::string& input);

        /**
         * @brief Пытается преобразовать строку в `DateTime` без выбрасывания исключений формата.
         * @param [in]  input  Входная строка.
         * @param [out] result Выходной объект для записи результата.
         * @return `true`, если преобразование прошло успешно; иначе `false`.
         * @note При неудаче значение `result` сбрасывается в `DateTime::MinValue` / не гарантируется.
         */
        static bool TryParse(const std::string& input, DateTime& result);

        /**
         * @brief Преобразует строку в `DateTime` строго по заданному шаблону формата.
         * @param [in] input  Входная строка.
         * @param [in] format Шаблон формата (например, `"yyyy-MM-dd"`).
         * @return Распознанный объект `DateTime`.
         * @throws std::invalid_argument Если строка не соответствует заданному формату.
         */
        static DateTime ParseExact(const std::string& input, const std::string& format);

        /**
         * @brief Преобразует строку в `DateTime`, подбирая первый подходящий шаблон из списка форматов.
         * @param [in] input   Входная строка.
         * @param [in] formats Список допустимых шаблонов форматов.
         * @return Распознанный объект `DateTime`.
         * @throws std::invalid_argument Если строка не соответствует ни одному из форматов.
         */
        static DateTime ParseExact(const std::string& input, const std::vector<std::string>& formats);

        /**
         * @brief Пытается преобразовать строку в `DateTime` по строго заданному шаблону без выбрасывания исключений.
         * @param [in]  input  Входная строка с датой.
         * @param [in]  format Строка формата (`yyyy`, `MM`, `dd`, `HH`, `mm`, `ss`).
         * @param [out] result Выходной объект для записи результата.
         * @return `true`, если парсинг прошёл успешно; иначе `false`.
         */
        static bool TryParseExact(const std::string& input, const std::string& format, DateTime& result);

        /**
         * @brief Пытается преобразовать строку в `DateTime` по первому совпавшему шаблону из списка форматов.
         * @param [in]  input   Входная строка с датой.
         * @param [in]  formats Список допустимых шаблонов форматов.
         * @param [out] result  Выходной объект для записи результата.
         * @return `true`, если парсинг прошёл успешно; иначе `false`.
         */
        static bool TryParseExact(const std::string& input, const std::vector<std::string>& formats, DateTime& result);


        ///////////////////////////////////////////////////////////////////////
        ///         КОНВЕРТАЦИЯ (UNIX / BINARY / FILETIME / OADATE)         ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Преобразует текущий экземпляр в Unix Time в секундах (с `01.01.1970 00:00:00 UTC`).
         * @return Количество секунд от начала эпохи Unix (может быть отрицательным для дат до 1970 года).
         */
        int64_t ToUnixTimeSeconds() const;

        /**
         * @brief Преобразует текущий экземпляр в Unix Time в миллисекундах (с `01.01.1970 00:00:00 UTC`).
         * @return Количество миллисекунд от начала эпохи Unix.
         */
        int64_t ToUnixTimeMilliseconds() const;

        /**
         * @brief Создаёт объект `DateTime` (UTC) из количества секунд Unix Time.
         * @param [in] seconds Количество секунд, прошедших с `01.01.1970 00:00:00 UTC`.
         * @return Объект `DateTime` с типом `DateTimeKind::Utc`.
         * @throws std::out_of_range Если итоговая дата выходит за пределы `[MinValue, MaxValue]`.
         */
        static DateTime FromUnixTimeSeconds(int64_t seconds);

        /**
         * @brief Создаёт объект `DateTime` (UTC) из количества миллисекунд Unix Time.
         * @param [in] milliseconds Количество миллисекунд, прошедших с `01.01.1970 00:00:00 UTC`.
         * @return Объект `DateTime` с типом `DateTimeKind::Utc`.
         * @throws std::out_of_range Если итоговая дата выходит за пределы `[MinValue, MaxValue]`.
         */
        static DateTime FromUnixTimeMilliseconds(int64_t milliseconds);

        /**
         * @brief Сериализует текущий объект в компактное 64-битное целое число (2 бита `Kind` + 62 бита `Ticks`).
         * @return Компактное бинарное представление объекта `DateTime`.
         */
        int64_t ToBinary() const;

        /**
         * @brief Восстанавливает объект `DateTime` из 64-битного бинарного представления `ToBinary()`.
         * @param [in] dateData Бинарные данные, ранее полученные методом `ToBinary()`.
         * @return Восстановленный экземпляр `DateTime` с сохранёнными `Kind` и `Ticks`.
         * @throws std::out_of_range Если тики выходят за `[MinValue, MaxValue]` либо закодирован недопустимый `DateTimeKind`.
         */
        static DateTime FromBinary(int64_t dateData);

        /**
         * @brief Преобразует текущий объект `DateTime` в формат Windows FILETIME (тики с `01.01.1601 00:00:00 UTC`).
         * @return 64-битное значение FILETIME (или `0`, если дата ранее 1601 года).
         * @note Если текущий экземпляр имеет тип `Local`, он автоматически приводится к UTC.
         */
        int64_t ToFileTime() const;

        /**
         * @brief Преобразует системное время Windows (`FILETIME`) в локальный `DateTime` (`DateTimeKind::Local`).
         * @param [in] fileTime Количество 100-наносекундных тиков с `01.01.1601 00:00:00 UTC`.
         * @return Объект `DateTime` в местном времени (`Kind = Local`).
         * @throws std::out_of_range Если `fileTime < 0` или итоговая дата выходит за пределы `[MinValue, MaxValue]`.
         * @note Эквивалентен вызову `FromFileTimeUtc(fileTime).ToLocalTime()`.
         */
        static DateTime FromFileTime(int64_t fileTime);

        /**
         * @brief Преобразует текущее значение в системное время Windows (`FILETIME`, UTC).
         * @return 64-битное число тиков с `01.01.1601 UTC` (или `0`, если дата ранее 1601 года).
         * @note Если текущий экземпляр имеет тип `Local`, он автоматически приводится к UTC.
         */
        int64_t ToFileTimeUtc() const;

        /**
         * @brief Преобразует системное время Windows (`FILETIME`) в объект `DateTime` с типом `DateTimeKind::Utc`.
         * @param [in] fileTime Количество 100-наносекундных тиков с `01.01.1601 00:00:00 UTC`.
         * @return Объект `DateTime` в формате UTC.
         * @throws std::out_of_range Если `fileTime < 0` или итоговая дата превышает `MaxValue`.
         */
        static DateTime FromFileTimeUtc(int64_t fileTime);

        /**
         * @brief Преобразует текущий экземпляр в дату OLE-автоматизации (Excel, COM, VB).
         * @return Значение `double`: целая часть — дни от `30.12.1899`, дробная часть — доля суток.
         * @throws std::overflow_error Если дата раньше 1 января 100 года (минимум для OLE Automation Date).
         */
        double ToOADate() const;

        /**
         * @brief Создаёт экземпляр `DateTime` (`DateTimeKind::Unspecified`) из даты OLE-автоматизации.
         * @param [in] value Число `double` (OLE Date; `0.0` соответствует `30 декабря 1899 года`).
         * @return Объект `DateTime` с типом `Unspecified`.
         * @throws std::out_of_range Если значение равно `NaN`/`Inf` или выходит за пределы `0100..9999` гг.
         * @note Корректно «расклеивает» отрицательные OLE-даты (например, `-1.25` означает `29.12.1899 06:00`).
         */
        static DateTime FromOADate(double value);


        ///////////////////////////////////////////////////////////////////////
        ///                      ОПЕРАТОРЫ СРАВНЕНИЯ                        ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Проверяет равенство двух дат по количеству тиков.
         * @param [in] value Правый операнд сравнения.
         * @return `true`, если тики равны; иначе `false`.
         */
        bool operator==(const DateTime& value) const;

        /**
         * @brief Проверяет неравенство двух дат по количеству тиков.
         * @param [in] value Правый операнд сравнения.
         * @return `true`, если тики различаются; иначе `false`.
         */
        bool operator!=(const DateTime& value) const;

        /**
         * @brief Проверяет, предшествует ли текущая дата значению `value`.
         * @param [in] value Правый операнд сравнения.
         * @return `true`, если `_ticks < value._ticks`; иначе `false`.
         */
        bool operator<(const DateTime& value) const;

        /**
         * @brief Проверяет, следует ли текущая дата после значения `value`.
         * @param [in] value Правый операнд сравнения.
         * @return `true`, если `_ticks > value._ticks`; иначе `false`.
         */
        bool operator>(const DateTime& value) const;

        /**
         * @brief Проверяет, меньше ли или равна текущая дата значению `value`.
         * @param [in] value Правый операнд сравнения.
         * @return `true`, если `_ticks <= value._ticks`; иначе `false`.
         */
        bool operator<=(const DateTime& value) const;

        /**
         * @brief Проверяет, больше ли или равна текущая дата значению `value`.
         * @param [in] value Правый операнд сравнения.
         * @return `true`, если `_ticks >= value._ticks`; иначе `false`.
         */
        bool operator>=(const DateTime& value) const;


        ///////////////////////////////////////////////////////////////////////
        ///                    АРИФМЕТИЧЕСКИЕ ОПЕРАТОРЫ                     ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Складывает тики текущей даты и `value`.
         * @param [in] value Прибавляемая дата `DateTime`.
         * @return Новый объект `DateTime` с типом `Kind` левого операнда.
         * @throws std::out_of_range Если результат выходит за пределы `[MinValue, MaxValue]`.
         */
        DateTime operator+(const DateTime& value) const;

        /**
         * @brief Вычитает тики `value` из тиков текущей даты.
         * @param [in] value Вычитаемая дата `DateTime`.
         * @return Новый объект `DateTime` с типом `Kind` левого операнда.
         * @throws std::out_of_range Если результат выходит за пределы `[MinValue, MaxValue]`.
         */
        DateTime operator-(const DateTime& value) const;

        /**
         * @brief Прибавляет интервал `TimeSpan` к текущей дате.
         * @param [in] value Прибавляемый интервал `TimeSpan`.
         * @return Новый объект `DateTime` с тем же `Kind`.
         * @throws std::out_of_range Если результат выходит за пределы `[MinValue, MaxValue]`.
         */
        DateTime operator+(const TimeSpan& value) const;

        /**
         * @brief Вычитает интервал `TimeSpan` из текущей даты.
         * @param [in] value Вычитаемый интервал `TimeSpan`.
         * @return Новый объект `DateTime` с тем же `Kind`.
         * @throws std::out_of_range Если результат выходит за пределы `[MinValue, MaxValue]`.
         */
        DateTime operator-(const TimeSpan& value) const;


        ///////////////////////////////////////////////////////////////////////
        ///           АРИФМЕТИЧЕСКИЕ ОПЕРАТОРЫ С ПРИСВАИВАНИЕМ              ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Прибавляет тики `value` к текущему экземпляру.
         * @param [in] value Прибавляемая дата `DateTime`.
         * @return Ссылка на `*this`.
         * @throws std::out_of_range Если результат выходит за пределы `[MinValue, MaxValue]`.
         */
        DateTime& operator+=(const DateTime& value);

        /**
         * @brief Вычитает тики `value` из текущего экземпляра.
         * @param [in] value Вычитаемая дата `DateTime`.
         * @return Ссылка на `*this`.
         * @throws std::out_of_range Если результат выходит за пределы `[MinValue, MaxValue]`.
         */
        DateTime& operator-=(const DateTime& value);

        /**
         * @brief Прибавляет интервал `TimeSpan` к текущему экземпляру.
         * @param [in] value Прибавляемый интервал `TimeSpan`.
         * @return Ссылка на `*this`.
         * @throws std::out_of_range Если результат выходит за пределы `[MinValue, MaxValue]`.
         */
        DateTime& operator+=(const TimeSpan& value);

        /**
         * @brief Вычитает интервал `TimeSpan` из текущего экземпляра.
         * @param [in] value Вычитаемый интервал `TimeSpan`.
         * @return Ссылка на `*this`.
         * @throws std::out_of_range Если результат выходит за пределы `[MinValue, MaxValue]`.
         */
        DateTime& operator-=(const TimeSpan& value);

        /**
         * @brief Оператор копирующего присваивания.
         * @param [in] value Исходный объект `DateTime`.
         * @return Ссылка на `*this`.
         */
        DateTime& operator=(const DateTime& value);

        /**
         * @brief Оператор перемещающего присваивания.
         * @param [in,out] value Перемещаемый объект `DateTime`.
         * @return Ссылка на `*this`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        DateTime& operator=(DateTime&& value) noexcept;


        ///////////////////////////////////////////////////////////////////////
        ///                   ПОТОКОВЫЕ ОПЕРАТОРЫ (<< / >>)                 ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Записывает текстовое представление даты и времени в поток вывода (`ToString("G")`).
         * @param [in,out] os Ссылка на поток вывода (`std::cout`, `std::ofstream` и т.д.).
         * @param [in]     ts Объект `DateTime` для вывода.
         * @return Ссылка на поток вывода `os` для цепочки вызовов.
         */
        friend std::ostream& operator<<(std::ostream& os, const DateTime& ts);

        /**
         * @brief Читает текстовое представление даты и времени из потока ввода.
         * @param [in,out] is Ссылка на поток ввода (`std::cin`, `std::istringstream` и т.д.).
         * @param [out]    ts Целевой объект `DateTime` для записи результата.
         * @return Ссылка на поток ввода `is`.
         * @note При ошибке разбора устанавливает флаг `std::ios::failbit` в потоке `is`.
         */
        friend std::istream& operator>>(std::istream& is, DateTime& ts);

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

#endif // LIBOTHER_DATETIME_H
