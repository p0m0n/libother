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
 
#include "Utils.h"

#include <array>

namespace other
{
    namespace
    {
        // Таблица отображения верхних 128 байтов (0x80..0xFF) кодировки Windows-1251 (CP1251) в кодовые точки Unicode.
        constexpr std::array<uint16_t, 128> kCp1251ToUnicode =
        {
            0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021, // 0x80..0x87
            0x20AC, 0x2030, 0x0409, 0x2039, 0x040A, 0x040C, 0x040B, 0x040F, // 0x88..0x8F
            0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, // 0x90..0x97
            0x003F, 0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F, // 0x98..0x9F
            0x00A0, 0x040E, 0x045E, 0x0408, 0x00A4, 0x0490, 0x00A6, 0x00A7, // 0xA0..0xA7
            0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407, // 0xA8..0xAF
            0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7, // 0xB0..0xB7
            0x0451, 0x2116, 0x0454, 0x00BB, 0x0458, 0x0405, 0x0455, 0x0457, // 0xB8..0xBF
            0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417, // 0xC0..0xC7
            0x0418, 0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F, // 0xC8..0xCF
            0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427, // 0xD0..0xD7
            0x0428, 0x0429, 0x042A, 0x042B, 0x042C, 0x042D, 0x042E, 0x042F, // 0xD8..0xDF
            0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437, // 0xE0..0xE7
            0x0438, 0x0439, 0x043A, 0x043B, 0x043C, 0x043D, 0x043E, 0x043F, // 0xE8..0xEF
            0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447, // 0xF0..0xF7
            0x0448, 0x0449, 0x044A, 0x044B, 0x044C, 0x044D, 0x044E, 0x044F  // 0xF8..0xFF
        };

        // Эвристически определяет UTF-16 LE / UTF-16 BE без маркера BOM по характерному чередованию NUL-байтов.
        bool DetectBomlessUtf16(std::string_view raw, bool& outBigEndian) noexcept
        {
            // Для надёжного определения нужно хотя бы несколько 16-битных символов.
            if (raw.size() < 4 || (raw.size() % 2) != 0)
                return false;

            const size_t samplePairs = std::min<size_t>(raw.size() / 2, 128U);
            size_t evenZero = 0;
            size_t oddZero  = 0;

            for (size_t i = 0; i < samplePairs; ++i)
            {
                if (raw[i * 2] == '\0')
                    ++evenZero;
                if (raw[i * 2 + 1] == '\0')
                    ++oddZero;
            }

            // В ASCII-насыщенном UTF-16 LE нули стоят в нечётных байтах, а в чётных их почти нет.
            if (oddZero >= (samplePairs / 2) && evenZero * 4 <= samplePairs)
            {
                outBigEndian = false;
                return true;
            }

            // В UTF-16 BE — зеркальная картина: нули в чётных байтах.
            if (evenZero >= (samplePairs / 2) && oddZero * 4 <= samplePairs)
            {
                outBigEndian = true;
                return true;
            }

            return false;
        }

        // Кодирует кодовую точку Unicode в UTF-8, заменяя некорректные значения на U+FFFD.
        void AppendUtf8Lossy(std::string& out, char32_t cp)
        {
            if (!utils::utf8::Utf8EncodeCodePoint(cp, out))
                utils::utf8::Utf8EncodeCodePoint(U'\uFFFD', out);
        }

        // Читает следующую кодовую точку Unicode из UTF-8, заменяя битые байты на U+FFFD.
        char32_t NextUtf8CodePointLossy(std::string_view utf8, size_t& pos)
        {
            char32_t cp = U'\uFFFD';
            if (!utils::utf8::Utf8DecodeCodePoint(utf8, pos, cp))
            {
                if (pos < utf8.size())
                    ++pos;
                return U'\uFFFD';
            }
            return cp;
        }

        // Конвертирует кодовую точку Unicode в байт Windows-1251 (непредставимые символы -> '?').
        char UnicodeToCp1251(char32_t cp) noexcept
        {
            if (cp <= 0x7FU)
                return static_cast<char>(cp);
            for (size_t i = 0; i < kCp1251ToUnicode.size(); ++i)
            {
                if (kCp1251ToUnicode[i] == cp)
                    return static_cast<char>(0x80U + i);
            }
            return '?';
        }

        // Шаблонный помощник кодирования последовательности 16-битных единиц UTF-16 (char16_t или 2-байтный wchar_t) в UTF-8 без reinterpret_cast.
        template <typename CharT>
        bool EncodeUtf16UnitsToUtf8(std::basic_string_view<CharT> input, std::string& output)
        {
            // Очищаем выходную строку и заранее резервируем память.
            output.clear();
            output.reserve(input.size());

            // Проходим по всем 16-битным кодовым единицам входной строки.
            for (size_t i = 0; i < input.size(); ++i)
            {
                // Преобразуем текущую кодовую единицу в беззнаковое 16-битное значение.
                const uint16_t unit = static_cast<uint16_t>(input[i]);
                char32_t cp = 0;

                if (unit >= 0xD800U && unit <= 0xDBFFU)
                {
                    // Старший суррогат обязан сопровождаться младшим суррогатом (0xDC00..0xDFFF).
                    if (i + 1 >= input.size())
                    {
                        output.clear();
                        return false;
                    }
                    // Считываем следующую кодовую единицу как младший суррогат.
                    const uint16_t low = static_cast<uint16_t>(input[++i]);
                    if (low < 0xDC00U || low > 0xDFFFU)
                    {
                        output.clear();
                        return false;
                    }
                    // Собираем полную кодовую точку Unicode из суррогатной пары.
                    cp = 0x10000U + ((static_cast<char32_t>(unit - 0xD800U) << 10) |
                        static_cast<char32_t>(low - 0xDC00U));
                }
                else if (unit >= 0xDC00U && unit <= 0xDFFFU)
                {
                    // Одиночный младший суррогат недопустим.
                    output.clear();
                    return false;
                }
                else
                {
                    // Обычный символ из Basic Multilingual Plane.
                    cp = static_cast<char32_t>(unit);
                }

                // Кодируем полученную кодовую точку в UTF-8 и дописываем в результат.
                if (!utils::utf8::Utf8EncodeCodePoint(cp, output))
                {
                    output.clear();
                    return false;
                }
            }
            return true;
        }

        // Шаблонный помощник кодирования последовательности 32-битных единиц UTF-32 (char32_t или 4-байтный wchar_t) в UTF-8 без reinterpret_cast.
        template <typename CharT>
        bool EncodeUtf32UnitsToUtf8(std::basic_string_view<CharT> input, std::string& output)
        {
            // Очищаем выходную строку и заранее резервируем память.
            output.clear();
            output.reserve(input.size());

            // Кодируем каждую кодовую точку напрямую через static_cast<char32_t>.
            for (CharT ch : input)
            {
                if (!utils::utf8::Utf8EncodeCodePoint(static_cast<char32_t>(ch), output))
                {
                    output.clear();
                    return false;
                }
            }
            return true;
        }
    }

    // Заполняет таблицу обратного поиска индексами символов алфавита (или -1) с проверкой границ.
    bool utils::BuildInverseMap(const std::string& input, size_t size, int16_t* result) noexcept
    {
        // Отклоняем нулевой указатель на выходной массив.
        if (result == nullptr)
            return false;

        // Инициализируем все 256 записей таблицы значением -1 (символ не найден).
        std::fill(result, result + 256, static_cast<int16_t>(-1));

        // Ограничиваем число обрабатываемых символов реальной длиной строки алфавита.
        const size_t effectiveSize = (size < input.size()) ? size : input.size();

        // Отклоняем алфавиты, размер которых превышает 256 символов.
        if (effectiveSize > 256)
            return false;

        // Записываем индекс каждого символа алфавита в ячейку по его беззнаковому коду байта.
        for (size_t i = 0; i < effectiveSize; ++i)
        {
            result[static_cast<uint8_t>(input[i])] = static_cast<int16_t>(i);
        }

        return true;
    }

    // Переключает кодовую страницу консоли на UTF-8 на Windows (на Linux не требуется).
    void utils::InitConsoleUtf8() noexcept
    {
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        ::SetConsoleOutputCP(CP_UTF8);
        ::SetConsoleCP(CP_UTF8);
#endif
    }

    // Кодирует одну кодовую точку Unicode (UTF-32) в 1..4 байта UTF-8 и дописывает в out.
    bool utils::utf8::Utf8EncodeCodePoint(char32_t codePoint, std::string& out)
    {
        // Отклоняем суррогаты UTF-16 и значения выше U+10FFFF.
        if (codePoint > 0x10FFFFU || (codePoint >= 0xD800U && codePoint <= 0xDFFFU))
            return false;

        if (codePoint <= 0x7FU)
        {
            // 1 байт: 0xxxxxxx
            out.push_back(static_cast<char>(codePoint));
        }
        else if (codePoint <= 0x7FFU)
        {
            // 2 байта: 110xxxxx 10xxxxxx
            out.push_back(static_cast<char>(0xC0U | ((codePoint >> 6) & 0x1FU)));
            out.push_back(static_cast<char>(0x80U | (codePoint & 0x3FU)));
        }
        else if (codePoint <= 0xFFFFU)
        {
            // 3 байта: 1110xxxx 10xxxxxx 10xxxxxx
            out.push_back(static_cast<char>(0xE0U | ((codePoint >> 12) & 0x0FU)));
            out.push_back(static_cast<char>(0x80U | ((codePoint >> 6) & 0x3FU)));
            out.push_back(static_cast<char>(0x80U | (codePoint & 0x3FU)));
        }
        else
        {
            // 4 байта: 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx
            out.push_back(static_cast<char>(0xF0U | ((codePoint >> 18) & 0x07U)));
            out.push_back(static_cast<char>(0x80U | ((codePoint >> 12) & 0x3FU)));
            out.push_back(static_cast<char>(0x80U | ((codePoint >> 6) & 0x3FU)));
            out.push_back(static_cast<char>(0x80U | (codePoint & 0x3FU)));
        }

        return true;
    }

    // Декодирует следующую кодовую точку Unicode из UTF-8 строки начиная с позиции offset.
    bool utils::utf8::Utf8DecodeCodePoint(std::string_view text, size_t& offset, char32_t& outCodePoint)
    {
        const size_t n = text.size();
        if (offset >= n)
            return false;

        const uint8_t c0 = static_cast<uint8_t>(text[offset]);

        if (c0 <= 0x7FU)
        {
            outCodePoint = static_cast<char32_t>(c0);
            offset += 1;
            return true;
        }
        else if ((c0 & 0xE0U) == 0xC0U)
        {
            // 2-байтовая последовательность; c0 < 0xC2 — запрещённый overlong.
            if (offset + 1 >= n || c0 < 0xC2U)
                return false;

            const uint8_t c1 = static_cast<uint8_t>(text[offset + 1]);
            if ((c1 & 0xC0U) != 0x80U)
                return false;

            outCodePoint = (static_cast<char32_t>(c0 & 0x1FU) << 6) |
                static_cast<char32_t>(c1 & 0x3FU);
            offset += 2;
            return true;
        }
        else if ((c0 & 0xF0U) == 0xE0U)
        {
            // 3-байтовая последовательность; отсекаем overlong (E0 80..9F) и суррогаты (ED A0..BF).
            if (offset + 2 >= n)
                return false;

            const uint8_t c1 = static_cast<uint8_t>(text[offset + 1]);
            const uint8_t c2 = static_cast<uint8_t>(text[offset + 2]);
            if ((c1 & 0xC0U) != 0x80U || (c2 & 0xC0U) != 0x80U)
                return false;
            if ((c0 == 0xE0U && c1 < 0xA0U) || (c0 == 0xEDU && c1 >= 0xA0U))
                return false;

            outCodePoint = (static_cast<char32_t>(c0 & 0x0FU) << 12) |
                (static_cast<char32_t>(c1 & 0x3FU) << 6) |
                static_cast<char32_t>(c2 & 0x3FU);
            offset += 3;
            return true;
        }
        else if ((c0 & 0xF8U) == 0xF0U)
        {
            // 4-байтовая последовательность; отсекаем overlong (F0 80..8F) и значения > U+10FFFF.
            if (offset + 3 >= n || c0 > 0xF4U)
                return false;

            const uint8_t c1 = static_cast<uint8_t>(text[offset + 1]);
            const uint8_t c2 = static_cast<uint8_t>(text[offset + 2]);
            const uint8_t c3 = static_cast<uint8_t>(text[offset + 3]);
            if ((c1 & 0xC0U) != 0x80U || (c2 & 0xC0U) != 0x80U || (c3 & 0xC0U) != 0x80U)
                return false;
            if ((c0 == 0xF0U && c1 < 0x90U) || (c0 == 0xF4U && c1 > 0x8FU))
                return false;

            outCodePoint = (static_cast<char32_t>(c0 & 0x07U) << 18) |
                (static_cast<char32_t>(c1 & 0x3FU) << 12) |
                (static_cast<char32_t>(c2 & 0x3FU) << 6) |
                static_cast<char32_t>(c3 & 0x3FU);
            offset += 4;
            return true;
        }

        return false;
    }

    // Проверяет, является ли строка корректной последовательностью UTF-8.
    bool utils::utf8::IsValidUtf8(std::string_view text)
    {
        size_t offset = 0;
        char32_t cp = 0;
        while (offset < text.size())
        {
            if (!Utf8DecodeCodePoint(text, offset, cp))
                return false;
        }
        return true;
    }

    // Подсчитывает количество символов (кодовых точек Unicode) в валидной UTF-8 строке.
    size_t utils::utf8::Utf8Length(std::string_view text)
    {
        size_t offset = 0;
        size_t count = 0;
        char32_t cp = 0;
        while (offset < text.size())
        {
            if (!Utf8DecodeCodePoint(text, offset, cp))
                return static_cast<size_t>(-1);
            ++count;
        }
        return count;
    }

    // Кодирует строку UTF-32 (std::u32string_view) в UTF-8 (std::string).
    bool utils::utf8::Utf32ToUtf8(std::u32string_view input, std::string& output)
    {
        return EncodeUtf32UnitsToUtf8(input, output);
    }

    // Декодирует строку UTF-8 (std::string_view) в UTF-32 (std::u32string).
    bool utils::utf8::Utf8ToUtf32(std::string_view input, std::u32string& output)
    {
        output.clear();
        output.reserve(input.size());
        size_t offset = 0;
        char32_t cp = 0;
        while (offset < input.size())
        {
            if (!Utf8DecodeCodePoint(input, offset, cp))
            {
                output.clear();
                return false;
            }
            output.push_back(cp);
        }
        return true;
    }

    // Кодирует строку UTF-16 (std::u16string_view, включая суррогатные пары) в UTF-8.
    bool utils::utf8::Utf16ToUtf8(std::u16string_view input, std::string& output)
    {
        return EncodeUtf16UnitsToUtf8(input, output);
    }

    // Декодирует строку UTF-8 (std::string_view) в UTF-16 (std::u16string, с суррогатными парами).
    bool utils::utf8::Utf8ToUtf16(std::string_view input, std::u16string& output)
    {
        output.clear();
        output.reserve(input.size());

        size_t offset = 0;
        char32_t cp = 0;
        while (offset < input.size())
        {
            if (!Utf8DecodeCodePoint(input, offset, cp))
            {
                output.clear();
                return false;
            }

            if (cp <= 0xFFFFU)
            {
                output.push_back(static_cast<char16_t>(cp));
            }
            else
            {
                // Разбиваем кодовую точку > U+FFFF на суррогатную пару UTF-16.
                const char32_t v = cp - 0x10000U;
                output.push_back(static_cast<char16_t>(0xD800U + (v >> 10)));
                output.push_back(static_cast<char16_t>(0xDC00U + (v & 0x3FFU)));
            }
        }
        return true;
    }

    // Кодирует кроссплатформенную широкую строку (std::wstring_view: UTF-16 на Windows, UTF-32 на Linux/macOS) в UTF-8.
    bool utils::utf8::WideToUtf8(std::wstring_view input, std::string& output)
    {
        // Гарантируем на этапе компиляции, что wchar_t имеет ширину 2 (UTF-16) или 4 (UTF-32) байта.
        static_assert(sizeof(wchar_t) == 2 || sizeof(wchar_t) == 4, "Unsupported wchar_t size");

        // Итерируем напрямую по wchar_t через шаблонный помощник без нарушения strict aliasing.
        if constexpr (sizeof(wchar_t) == 2)
        {
            return EncodeUtf16UnitsToUtf8(input, output);
        }
        else
        {
            return EncodeUtf32UnitsToUtf8(input, output);
        }
    }

    // Декодирует UTF-8 строку в кроссплатформенную std::wstring (UTF-16 на Windows, UTF-32 на Linux/macOS).
    bool utils::utf8::Utf8ToWide(std::string_view input, std::wstring& output)
    {
        static_assert(sizeof(wchar_t) == 2 || sizeof(wchar_t) == 4, "Unsupported wchar_t size");

        output.clear();
        if constexpr (sizeof(wchar_t) == 2)
        {
            std::u16string u16;
            if (!Utf8ToUtf16(input, u16))
                return false;
            output.assign(u16.begin(), u16.end());
            return true;
        }
        else
        {
            std::u32string u32;
            if (!Utf8ToUtf32(input, u32))
                return false;
            output.assign(u32.begin(), u32.end());
            return true;
        }
    }

    // Определяет кодировку сырого байтового буфера по BOM, эвристике UTF-16 и валидации UTF-8.
    utils::utf8::TextEncoding utils::utf8::DetectEncoding(std::string_view raw, TextEncoding fallbackEncoding) noexcept
    {
        // 1. UTF-32 LE BOM (FF FE 00 00) — проверяем строго ДО UTF-16 LE BOM (FF FE).
        if (raw.size() >= 4 &&
            static_cast<unsigned char>(raw[0]) == 0xFFU &&
            static_cast<unsigned char>(raw[1]) == 0xFEU &&
            static_cast<unsigned char>(raw[2]) == 0x00U &&
            static_cast<unsigned char>(raw[3]) == 0x00U)
        {
            return TextEncoding::Utf32Le;
        }

        // 2. UTF-32 BE BOM (00 00 FE FF).
        if (raw.size() >= 4 &&
            static_cast<unsigned char>(raw[0]) == 0x00U &&
            static_cast<unsigned char>(raw[1]) == 0x00U &&
            static_cast<unsigned char>(raw[2]) == 0xFEU &&
            static_cast<unsigned char>(raw[3]) == 0xFFU)
        {
            return TextEncoding::Utf32Be;
        }

        // 3. UTF-16 LE BOM (FF FE) — стандартная кодировка системных INI-файлов Windows.
        if (raw.size() >= 2 &&
            static_cast<unsigned char>(raw[0]) == 0xFFU &&
            static_cast<unsigned char>(raw[1]) == 0xFEU)
        {
            return TextEncoding::Utf16Le;
        }

        // 4. UTF-16 BE BOM (FE FF).
        if (raw.size() >= 2 &&
            static_cast<unsigned char>(raw[0]) == 0xFEU &&
            static_cast<unsigned char>(raw[1]) == 0xFFU)
        {
            return TextEncoding::Utf16Be;
        }

        // 5. UTF-8 BOM (EF BB BF).
        if (raw.size() >= 3 &&
            static_cast<unsigned char>(raw[0]) == 0xEFU &&
            static_cast<unsigned char>(raw[1]) == 0xBBU &&
            static_cast<unsigned char>(raw[2]) == 0xBFU)
        {
            return TextEncoding::Utf8Bom;
        }

        // 6. Проверяем UTF-16 LE/BE без BOM.
        bool isBigEndian = false;
        if (DetectBomlessUtf16(raw, isBigEndian))
            return isBigEndian ? TextEncoding::Utf16Be : TextEncoding::Utf16Le;

        // 7. Проверяем валидный UTF-8 без BOM.
        if (IsValidUtf8(raw))
            return TextEncoding::Utf8;

        // 8. Возвращаем резервную однобайтовую кодировку.
        return (fallbackEncoding == TextEncoding::Latin1) ? TextEncoding::Latin1 : TextEncoding::Windows1251;
    }

    // Декодирует сырой байтовый буфер UTF-16 (LE или BE) в UTF-8 с поддержкой суррогатных пар.
    std::string utils::utf8::Utf16BytesToUtf8(std::string_view raw, bool bigEndian)
    {
        std::string out;
        out.reserve(raw.size());

        // Читаем по 2 байта; неполный последний байт безопасно игнорируем.
        const size_t pairCount = raw.size() / 2;
        for (size_t i = 0; i < pairCount; ++i)
        {
            const unsigned char b0 = static_cast<unsigned char>(raw[i * 2]);
            const unsigned char b1 = static_cast<unsigned char>(raw[i * 2 + 1]);
            const uint16_t u1 = bigEndian
                ? static_cast<uint16_t>((static_cast<uint16_t>(b0) << 8U) | b1)
                : static_cast<uint16_t>((static_cast<uint16_t>(b1) << 8U) | b0);

            if (u1 >= 0xD800U && u1 <= 0xDBFFU)
            {
                // Старший суррогат: пробуем прочитать парный младший суррогат.
                if (i + 1 < pairCount)
                {
                    const unsigned char n0 = static_cast<unsigned char>(raw[(i + 1) * 2]);
                    const unsigned char n1 = static_cast<unsigned char>(raw[(i + 1) * 2 + 1]);
                    const uint16_t u2 = bigEndian
                        ? static_cast<uint16_t>((static_cast<uint16_t>(n0) << 8U) | n1)
                        : static_cast<uint16_t>((static_cast<uint16_t>(n1) << 8U) | n0);

                    if (u2 >= 0xDC00U && u2 <= 0xDFFFU)
                    {
                        const char32_t cp = 0x10000U +
                            ((static_cast<char32_t>(u1 - 0xD800U) << 10U) | static_cast<char32_t>(u2 - 0xDC00U));
                        AppendUtf8Lossy(out, cp);
                        ++i;
                        continue;
                    }
                }
                AppendUtf8Lossy(out, U'\uFFFD');
            }
            else
            {
                AppendUtf8Lossy(out, static_cast<char32_t>(u1));
            }
        }

        return out;
    }

    // Декодирует сырой байтовый буфер UTF-32 (LE или BE) в UTF-8.
    std::string utils::utf8::Utf32BytesToUtf8(std::string_view raw, bool bigEndian)
    {
        std::string out;
        out.reserve(raw.size() / 4U);

        const size_t quadCount = raw.size() / 4U;
        for (size_t i = 0; i < quadCount; ++i)
        {
            const unsigned char b0 = static_cast<unsigned char>(raw[i * 4]);
            const unsigned char b1 = static_cast<unsigned char>(raw[i * 4 + 1]);
            const unsigned char b2 = static_cast<unsigned char>(raw[i * 4 + 2]);
            const unsigned char b3 = static_cast<unsigned char>(raw[i * 4 + 3]);

            const char32_t cp = bigEndian
                ? ((static_cast<char32_t>(b0) << 24U) | (static_cast<char32_t>(b1) << 16U) |
                   (static_cast<char32_t>(b2) << 8U)  | static_cast<char32_t>(b3))
                : ((static_cast<char32_t>(b3) << 24U) | (static_cast<char32_t>(b2) << 16U) |
                   (static_cast<char32_t>(b1) << 8U)  | static_cast<char32_t>(b0));

            AppendUtf8Lossy(out, cp);
        }

        return out;
    }

    // Декодирует однобайтовую строку Windows-1251 (CP1251) в UTF-8.
    std::string utils::utf8::Cp1251ToUtf8(std::string_view raw)
    {
        std::string out;
        out.reserve(raw.size() * 2U);

        for (unsigned char b : raw)
        {
            if (b < 0x80U)
                out.push_back(static_cast<char>(b));
            else
                AppendUtf8Lossy(out, static_cast<char32_t>(kCp1251ToUnicode[b - 0x80U]));
        }

        return out;
    }

    // Кодирует строку UTF-8 в однобайтовую кодировку Windows-1251 (CP1251).
    std::string utils::utf8::Utf8ToCp1251(std::string_view utf8)
    {
        std::string out;
        out.reserve(utf8.size());

        size_t pos = 0;
        while (pos < utf8.size())
            out.push_back(UnicodeToCp1251(NextUtf8CodePointLossy(utf8, pos)));

        return out;
    }

    // Декодирует однобайтовую строку ISO-8859-1 (Latin-1) в UTF-8.
    std::string utils::utf8::Latin1ToUtf8(std::string_view raw)
    {
        std::string out;
        out.reserve(raw.size() * 2U);

        for (unsigned char b : raw)
            AppendUtf8Lossy(out, static_cast<char32_t>(b));

        return out;
    }

    // Кодирует строку UTF-8 в однобайтовую кодировку ISO-8859-1 (Latin-1).
    std::string utils::utf8::Utf8ToLatin1(std::string_view utf8)
    {
        std::string out;
        out.reserve(utf8.size());

        size_t pos = 0;
        while (pos < utf8.size())
        {
            const char32_t cp = NextUtf8CodePointLossy(utf8, pos);
            out.push_back((cp <= 0xFFU) ? static_cast<char>(cp) : '?');
        }

        return out;
    }

    // Автоматически определяет кодировку буфера raw (удаляя BOM) и конвертирует его в UTF-8.
    std::string utils::utf8::DecodeToUtf8(std::string_view raw, TextEncoding fallbackEncoding, TextEncoding* outDetected)
    {
        const TextEncoding detected = DetectEncoding(raw, fallbackEncoding);
        if (outDetected != nullptr)
            *outDetected = detected;

        switch (detected)
        {
            case TextEncoding::Utf32Le:
                // Проверяем наличие 4-байтного BOM FF FE 00 00 перед пропуском.
                return Utf32BytesToUtf8((raw.size() >= 4) ? raw.substr(4) : raw, false);

            case TextEncoding::Utf32Be:
                return Utf32BytesToUtf8((raw.size() >= 4) ? raw.substr(4) : raw, true);

            case TextEncoding::Utf16Le:
            {
                const bool hasBom = (raw.size() >= 2 &&
                    static_cast<unsigned char>(raw[0]) == 0xFFU &&
                    static_cast<unsigned char>(raw[1]) == 0xFEU);
                return Utf16BytesToUtf8(hasBom ? raw.substr(2) : raw, false);
            }

            case TextEncoding::Utf16Be:
            {
                const bool hasBom = (raw.size() >= 2 &&
                    static_cast<unsigned char>(raw[0]) == 0xFEU &&
                    static_cast<unsigned char>(raw[1]) == 0xFFU);
                return Utf16BytesToUtf8(hasBom ? raw.substr(2) : raw, true);
            }

            case TextEncoding::Utf8Bom:
                return std::string((raw.size() >= 3) ? raw.substr(3) : raw);

            case TextEncoding::Latin1:
                return Latin1ToUtf8(raw);

            case TextEncoding::Windows1251:
                return Cp1251ToUtf8(raw);

            case TextEncoding::Utf8:
            case TextEncoding::Auto:
            default:
                return std::string(raw);
        }
    }

    // Кодирует UTF-8 строку в указанную выходную кодировку.
    std::string utils::utf8::EncodeFromUtf8(std::string_view utf8, TextEncoding encoding)
    {
        switch (encoding)
        {
            case TextEncoding::Auto:
            case TextEncoding::Utf8:
                return std::string(utf8);

            case TextEncoding::Utf8Bom:
            {
                std::string out;
                out.reserve(utf8.size() + 3U);
                out.append("\xEF\xBB\xBF", 3);
                out.append(utf8);
                return out;
            }

            case TextEncoding::Utf16Le:
            case TextEncoding::Utf16Be:
            {
                const bool bigEndian = (encoding == TextEncoding::Utf16Be);
                std::string out;
                out.reserve(utf8.size() * 2U + 2U);

                if (bigEndian)
                {
                    out.push_back(static_cast<char>(0xFEU));
                    out.push_back(static_cast<char>(0xFFU));
                }
                else
                {
                    out.push_back(static_cast<char>(0xFFU));
                    out.push_back(static_cast<char>(0xFEU));
                }

                auto push16 = [&out, bigEndian](uint16_t unit)
                {
                    if (bigEndian)
                    {
                        out.push_back(static_cast<char>((unit >> 8U) & 0xFFU));
                        out.push_back(static_cast<char>(unit & 0xFFU));
                    }
                    else
                    {
                        out.push_back(static_cast<char>(unit & 0xFFU));
                        out.push_back(static_cast<char>((unit >> 8U) & 0xFFU));
                    }
                };

                size_t pos = 0;
                while (pos < utf8.size())
                {
                    const char32_t cp = NextUtf8CodePointLossy(utf8, pos);
                    if (cp <= 0xFFFFU)
                    {
                        push16(static_cast<uint16_t>(cp));
                    }
                    else
                    {
                        // Кодируем символы за пределами BMP в суррогатную пару UTF-16.
                        const char32_t v = cp - 0x10000U;
                        push16(static_cast<uint16_t>(0xD800U + (v >> 10U)));
                        push16(static_cast<uint16_t>(0xDC00U + (v & 0x3FFU)));
                    }
                }
                return out;
            }

            case TextEncoding::Utf32Le:
            case TextEncoding::Utf32Be:
            {
                const bool bigEndian = (encoding == TextEncoding::Utf32Be);
                std::string out;
                out.reserve(utf8.size() * 4U + 4U);

                auto push32 = [&out, bigEndian](uint32_t cp)
                {
                    if (bigEndian)
                    {
                        out.push_back(static_cast<char>((cp >> 24U) & 0xFFU));
                        out.push_back(static_cast<char>((cp >> 16U) & 0xFFU));
                        out.push_back(static_cast<char>((cp >> 8U) & 0xFFU));
                        out.push_back(static_cast<char>(cp & 0xFFU));
                    }
                    else
                    {
                        out.push_back(static_cast<char>(cp & 0xFFU));
                        out.push_back(static_cast<char>((cp >> 8U) & 0xFFU));
                        out.push_back(static_cast<char>((cp >> 16U) & 0xFFU));
                        out.push_back(static_cast<char>((cp >> 24U) & 0xFFU));
                    }
                };

                push32(0x0000FEFFU);
                size_t pos = 0;
                while (pos < utf8.size())
                    push32(static_cast<uint32_t>(NextUtf8CodePointLossy(utf8, pos)));
                return out;
            }

            case TextEncoding::Windows1251:
                return Utf8ToCp1251(utf8);

            case TextEncoding::Latin1:
                return Utf8ToLatin1(utf8);
        }

        return std::string(utf8);
    }
}
