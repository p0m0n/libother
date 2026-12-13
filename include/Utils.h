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

#ifndef LIBOTHER_UTILS_H
#define LIBOTHER_UTILS_H


#include "Define.h"


namespace other::utils
{
    ///////////////////////////////////////////////////////////////////////////
    ///              СИСТЕМНЫЕ УТИЛИТЫ И ТАБЛИЦЫ ПОИСКА                     ///
    ///////////////////////////////////////////////////////////////////////////

    /**
     * @brief Создаёт таблицу быстрого обратного поиска (Lookup Table) по алфавиту.
     *
     * Заполняет массив из 256 элементов значениями `-1`, после чего для каждого символа алфавита
     * записывает его индекс `0..effectiveSize-1` по коду байта.
     * @param [in]  input  Строка алфавита.
     * @param [in]  size   Число символов алфавита для индексации (ограничивается сверху длиной `input.size()`).
     * @param [out] result Указатель на буфер из 256 элементов типа `int16_t`.
     * @return `true` при успехе; `false`, если `result == nullptr` или эффективный размер алфавита превышает `256`.
     * @note Гарантированно не выбрасывает исключений (`noexcept`).
     */
    bool BuildInverseMap(const std::string& input, size_t size, int16_t* result) noexcept;

    /**
     * @brief Настраивает консоль процесса для корректного ввода и вывода текста в кодировке UTF-8.
     *
     * Рекомендуется вызывать один раз в самом начале `main()` до первого обращения к `std::cout` / `std::cerr`.
     * @note Гарантированно не выбрасывает исключений (`noexcept`).
     *       Для корректной работы строковых литералов в MSVC также рекомендуется включить флаг компилятора `/utf-8`.
     */
    void InitConsoleUtf8() noexcept;


    ///////////////////////////////////////////////////////////////////////////
    ///         КОДИРОВАНИЕ И ВАЛИДАЦИЯ UTF-8 / UTF-16 / UTF-32             ///
    ///////////////////////////////////////////////////////////////////////////

    namespace utf8
    {
        /**
         * @brief Кодирует одну кодовую точку Unicode (UTF-32) в 1..4 байта UTF-8 и дописывает в `out`.
         * @param [in]  codePoint Кодовая точка Unicode (`U+0000..U+10FFFF`, исключая суррогаты `U+D800..U+DFFF`).
         * @param [out] out       Целевая UTF-8 строка, в конец которой добавляются байты.
         * @return `true` при успехе; `false`, если кодовая точка недопустима.
         * @note При ошибке строка `out` не изменяется.
         */
        bool Utf8EncodeCodePoint(char32_t codePoint, std::string& out);

        /**
         * @brief Декодирует следующую кодовую точку Unicode из UTF-8 строки начиная с позиции `offset`.
         * @param [in]     text         Исходная UTF-8 строка.
         * @param [in,out] offset       Текущий индекс байта (при успехе сдвигается на длину декодированного символа).
         * @param [out]    outCodePoint Декодированная кодовая точка Unicode.
         * @return `true` при успехе; `false` при невалидной UTF-8 последовательности или выходе за границы.
         * @note Отклоняет избыточные (overlong) кодировки и суррогатные кодовые точки `U+D800..U+DFFF`.
         */
        bool Utf8DecodeCodePoint(std::string_view text, size_t& offset, char32_t& outCodePoint);

        /**
         * @brief Проверяет, является ли строка корректной последовательностью UTF-8.
         * @param [in] text Проверяемая строка.
         * @return `true`, если строка содержит валидный UTF-8; иначе `false`.
         * @note Пустая строка считается валидной UTF-8 последовательностью.
         */
        bool IsValidUtf8(std::string_view text);

        /**
         * @brief Подсчитывает количество символов (кодовых точек Unicode) в валидной UTF-8 строке.
         * @param [in] text Входная строка UTF-8.
         * @return Количество кодовых точек или `static_cast<size_t>(-1)` при невалидном UTF-8.
         * @note Возвращает именно число кодовых точек Unicode, а не размер строки в байтах.
         */
        size_t Utf8Length(std::string_view text);

        /**
         * @brief Кодирует строку UTF-32 в UTF-8.
         * @param [in]  input  Входная строка UTF-32.
         * @param [out] output Результирующая строка UTF-8.
         * @return `true` при успехе; `false` при недопустимой кодовой точке.
         * @note Предыдущее содержимое `output` перезаписывается (при ошибке `output` очищается).
         */
        bool Utf32ToUtf8(std::u32string_view input, std::string& output);

        /**
         * @brief Декодирует строку UTF-8 в UTF-32.
         * @param [in]  input  Входная строка UTF-8.
         * @param [out] output Результирующая строка UTF-32.
         * @return `true` при успехе; `false` при невалидном UTF-8.
         * @note Предыдущее содержимое `output` перезаписывается (при ошибке `output` очищается).
         */
        bool Utf8ToUtf32(std::string_view input, std::u32string& output);

        /**
         * @brief Кодирует строку UTF-16 (включая суррогатные пары) в UTF-8.
         * @param [in]  input  Входная строка UTF-16.
         * @param [out] output Результирующая строка UTF-8.
         * @return `true` при успехе; `false` при некорректной или незавершённой суррогатной паре.
         * @note Предыдущее содержимое `output` перезаписывается (при ошибке `output` очищается).
         */
        bool Utf16ToUtf8(std::u16string_view input, std::string& output);

        /**
         * @brief Декодирует строку UTF-8 в UTF-16 (с формированием суррогатных пар).
         * @param [in]  input  Входная строка UTF-8.
         * @param [out] output Результирующая строка UTF-16.
         * @return `true` при успехе; `false` при невалидном UTF-8.
         * @note Предыдущее содержимое `output` перезаписывается (при ошибке `output` очищается).
         */
        bool Utf8ToUtf16(std::string_view input, std::u16string& output);

        /**
         * @brief Кодирует широкую строку `std::wstring_view` (UTF-16 на Windows, UTF-32 на Linux) в UTF-8.
         * @param [in]  input  Входная широкая строка.
         * @param [out] output Результирующая строка UTF-8.
         * @return `true` при успехе; `false` при ошибке кодирования.
         * @note Размер `wchar_t` определяется на этапе компиляции (`sizeof(wchar_t) == 2` или `4`).
         */
        bool WideToUtf8(std::wstring_view input, std::string& output);

        /**
         * @brief Декодирует строку UTF-8 в `std::wstring` (UTF-16 на Windows, UTF-32 на Linux).
         * @param [in]  input  Входная строка UTF-8.
         * @param [out] output Результирующая широкая строка.
         * @return `true` при успехе; `false` при невалидном UTF-8.
         * @note Размер `wchar_t` определяется на этапе компиляции (`sizeof(wchar_t) == 2` или `4`).
         */
        bool Utf8ToWide(std::string_view input, std::wstring& output);
    } // !End namespace utf8.


    ///////////////////////////////////////////////////////////////////////////
    ///            ШАБЛОННЫЙ ПАРСИНГ И ФОРМАТИРОВАНИЕ ЧИСЕЛ                 ///
    ///////////////////////////////////////////////////////////////////////////

    namespace hpp
    {
        /**
         * @brief Строго и локально-независимо парсит строку как знаковое целое число типа `T`.
         *
         * Использует `std::from_chars` (основание 10), отклоняя ведущие и хвостовые пробелы,
         * посторонние символы и выход за диапазон типа `T`.
         * @tparam T Знаковый целочисленный тип (удовлетворяет `std::signed_integral<T>`).
         * @param [in]  line     Исходная строка с десятичным числом.
         * @param [out] outValue Выходное значение (не изменяется при ошибке).
         * @return `true` при успешном разборе всей строки; `false` при ошибке формата или переполнении.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        template <typename T>
        requires (std::signed_integral<T>)
        bool ParseSignedInt(const std::string& line, T& outValue) noexcept
        {
            if (line.empty())
                return false;

            T parsed{};
            const char* const begin = line.data();
            const char* const end   = begin + line.size();
            const auto [ptr, ec]    = std::from_chars(begin, end, parsed, 10);

            if (ec != std::errc{} || ptr != end)
                return false;

            outValue = parsed;
            return true;
        }

        /**
         * @brief Строго и локально-независимо парсит строку как беззнаковое целое число типа `T`.
         *
         * Использует `std::from_chars` (основание 10), отклоняя знак `'-'`, ведущие и хвостовые пробелы,
         * посторонние символы и выход за диапазон типа `T`.
         * @tparam T Беззнаковый целочисленный тип, отличный от `bool`.
         * @param [in]  line     Исходная строка с десятичным числом.
         * @param [out] outValue Выходное значение (не изменяется при ошибке).
         * @return `true` при успешном разборе всей строки; `false` при ошибке формата или переполнении.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        template <typename T>
        requires (std::unsigned_integral<T> && !std::same_as<std::remove_cv_t<T>, bool>)
        bool ParseUnsignedInt(const std::string& line, T& outValue) noexcept
        {
            if (line.empty())
                return false;

            T parsed{};
            const char* const begin = line.data();
            const char* const end   = begin + line.size();
            const auto [ptr, ec]    = std::from_chars(begin, end, parsed, 10);

            if (ec != std::errc{} || ptr != end)
                return false;

            outValue = parsed;
            return true;
        }

        /**
         * @brief Строго и локально-независимо парсит конечное вещественное число типа `T`.
         *
         * Использует `std::from_chars` (классическая C-локаль с точкой `'.'`), отклоняя `NaN`, `Inf`,
         * ведущие и хвостовые пробелы, а также любые посторонние символы.
         * @tparam T Тип с плавающей точкой (удовлетворяет `std::floating_point<T>`).
         * @param [in]  line     Исходная строка с вещественным числом.
         * @param [out] outValue Выходное значение (не изменяется при ошибке).
         * @return `true` при успешном разборе конечного числа; `false` при ошибке формата, `NaN`/`Inf` или переполнении.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        template <typename T>
        requires (std::floating_point<T>)
        bool ParseFiniteFloat(const std::string& line, T& outValue) noexcept
        {
            if (line.empty())
                return false;

            T parsed{};
            const char* const begin = line.data();
            const char* const end   = begin + line.size();
            const auto [ptr, ec]    = std::from_chars(begin, end, parsed);

            if (ec != std::errc{} || ptr != end || !std::isfinite(parsed))
                return false;

            outValue = parsed;
            return true;
        }

        /**
         * @brief Форматирует вещественное число в классической C-локали с заданной точностью и завершающим `'\n'`.
         * @tparam T Тип с плавающей точкой (удовлетворяет `std::floating_point<T>`).
         * @param [in] value     Форматируемое число.
         * @param [in] precision Число значащих цифр для `std::setprecision`.
         * @return Отформатированная строка с завершающим переводом строки `'\n'`.
         * @note Десятичный разделитель всегда точка `'.'` независимо от системной локали.
         */
        template <typename T>
        requires (std::floating_point<T>)
        std::string FormatFloatLine(T value, int precision)
        {
            std::ostringstream oss;
            oss.imbue(std::locale::classic());
            oss << std::setprecision(precision) << value << '\n';
            return oss.str();
        }
    } // !End namespace hpp.
}

#endif // LIBOTHER_UTILS_H
