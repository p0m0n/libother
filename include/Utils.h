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

        /**
         * @enum TextEncoding
         * @brief Поддерживаемые кодировки текста для автоопределения и перекодирования сырых буферов.
         */
        enum class TextEncoding
        {
            Auto = 0,       ///< При чтении — автоопределение; при записи — UTF-8 без маркера BOM.
            Utf8,           ///< UTF-8 без маркера BOM.
            Utf8Bom,        ///< UTF-8 с маркером BOM (`EF BB BF`).
            Utf16Le,        ///< UTF-16 Little-Endian (с BOM `FF FE` при записи; при чтении допускается без BOM).
            Utf16Be,        ///< UTF-16 Big-Endian (с BOM `FE FF` при записи; при чтении допускается без BOM).
            Utf32Le,        ///< UTF-32 Little-Endian (BOM `FF FE 00 00`).
            Utf32Be,        ///< UTF-32 Big-Endian (BOM `00 00 FE FF`).
            Windows1251,    ///< Однобайтовая кириллическая кодировка Windows-1251 (CP1251).
            Latin1          ///< Однобайтовая кодировка ISO-8859-1 (Latin-1, прямое отображение `0x00..0xFF`).
        };

        /**
         * @brief Определяет кодировку сырого байтового буфера по BOM, эвристике UTF-16 и валидации UTF-8.
         * @param [in] raw              Исходный байтовый буфер.
         * @param [in] fallbackEncoding Однобайтовая кодировка, возвращаемая если буфер не является валидным UTF-8
         *                              (обычно `TextEncoding::Windows1251` или `TextEncoding::Latin1`).
         * @return Определённая кодировка текста (`TextEncoding`).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        TextEncoding DetectEncoding(std::string_view raw,
                                    TextEncoding fallbackEncoding = TextEncoding::Windows1251) noexcept;

        /**
         * @brief Декодирует сырой байтовый буфер UTF-16 (LE или BE) в UTF-8 с поддержкой суррогатных пар.
         * @param [in] raw       Байтовый буфер UTF-16 (без BOM).
         * @param [in] bigEndian `true` для UTF-16 BE; `false` для UTF-16 LE.
         * @return Строка в кодировке UTF-8 (некорректные суррогаты заменяются на `U+FFFD`).
         */
        std::string Utf16BytesToUtf8(std::string_view raw, bool bigEndian);

        /**
         * @brief Декодирует сырой байтовый буфер UTF-32 (LE или BE) в UTF-8.
         * @param [in] raw       Байтовый буфер UTF-32 (без BOM).
         * @param [in] bigEndian `true` для UTF-32 BE; `false` для UTF-32 LE.
         * @return Строка в кодировке UTF-8 (недопустимые кодовые точки заменяются на `U+FFFD`).
         */
        std::string Utf32BytesToUtf8(std::string_view raw, bool bigEndian);

        /**
         * @brief Декодирует однобайтовую строку Windows-1251 (CP1251) в UTF-8.
         * @param [in] raw Исходная строка в кодировке Windows-1251.
         * @return Строка в кодировке UTF-8.
         */
        std::string Cp1251ToUtf8(std::string_view raw);

        /**
         * @brief Кодирует строку UTF-8 в однобайтовую кодировку Windows-1251 (CP1251).
         * @param [in] utf8 Исходная строка в кодировке UTF-8.
         * @return Строка в кодировке Windows-1251 (непредставимые символы заменяются на `'?'`).
         */
        std::string Utf8ToCp1251(std::string_view utf8);

        /**
         * @brief Декодирует однобайтовую строку ISO-8859-1 (Latin-1) в UTF-8.
         * @param [in] raw Исходная строка в кодировке Latin-1.
         * @return Строка в кодировке UTF-8.
         */
        std::string Latin1ToUtf8(std::string_view raw);

        /**
         * @brief Кодирует строку UTF-8 в однобайтовую кодировку ISO-8859-1 (Latin-1).
         * @param [in] utf8 Исходная строка в кодировке UTF-8.
         * @return Строка в кодировке Latin-1 (символы `> U+00FF` заменяются на `'?'`).
         */
        std::string Utf8ToLatin1(std::string_view utf8);

        /**
         * @brief Автоматически определяет кодировку буфера `raw` (удаляя BOM) и конвертирует его в UTF-8.
         * @param [in]  raw              Исходный байтовый буфер.
         * @param [in]  fallbackEncoding Резервная однобайтовая кодировка (`Windows1251` или `Latin1`) для не-UTF-8 данных.
         * @param [out] outDetected      Опциональный указатель для записи определённой кодировки (может быть `nullptr`).
         * @return Строка в кодировке UTF-8 без маркера BOM.
         */
        std::string DecodeToUtf8(std::string_view raw,
                                 TextEncoding fallbackEncoding = TextEncoding::Windows1251,
                                 TextEncoding* outDetected = nullptr);

        /**
         * @brief Кодирует UTF-8 строку в указанную выходную кодировку (добавляя BOM для UTF-8 BOM / UTF-16 / UTF-32).
         * @param [in] utf8     Исходная строка в кодировке UTF-8 (без BOM).
         * @param [in] encoding Целевая кодировка (`TextEncoding::Auto` трактуется как `TextEncoding::Utf8`).
         * @return Закодированный байтовый буфер, готовый к записи в файл или поток.
         */
        std::string EncodeFromUtf8(std::string_view utf8, TextEncoding encoding);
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
