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
 
#include "Base.h"
#include "private/PrivateBase.hpp"


namespace other::crypt
{
    namespace
    {
        // Локально-независимо преобразует латинские строчные буквы ASCII ('a'..'z') в верхний регистр.
        std::string ToAsciiUpper(const std::string& input)
        {
            // Создаём копию входной строки, чтобы не изменять исходные данные вызывающего кода.
            std::string normalized = input;
            for (char& ch : normalized)
            {
                // Проверяем попадание символа в диапазон строчных латинских букв ASCII без зависимости от локали.
                if (ch >= 'a' && ch <= 'z')
                    ch = static_cast<char>(ch - ('a' - 'A'));
            }
            // Возвращаем строку, приведённую к верхнему регистру.
            return normalized;
        }

        // Нормализует строку Base32 Crockford: приводит к верхнему регистру, удаляет '-' и мапит I/L->1, O->0.
        std::string NormalizeCrockford(const std::string& input)
        {
            // Создаём буфер результата и сразу резервируем память под максимальный возможный размер.
            std::string normalized;
            normalized.reserve(input.size());

            // Последовательно обрабатываем каждый символ исходной строки.
            for (char ch : input)
            {
                // Дефисы допускаются спецификацией Crockford для удобочитаемости и полностью игнорируются.
                if (ch == '-')
                    continue;

                // Приводим строчные латинские буквы ASCII к верхнему регистру.
                if (ch >= 'a' && ch <= 'z')
                    ch = static_cast<char>(ch - ('a' - 'A'));

                // Заменяем визуально неоднозначные буквы на соответствующие им цифры по стандарту Crockford.
                if (ch == 'I' || ch == 'L')
                    ch = '1';
                else if (ch == 'O')
                    ch = '0';

                // Добавляем нормализованный символ в результирующую строку.
                normalized.push_back(ch);
            }

            // Возвращаем подготовленную к декодированию строку.
            return normalized;
        }
    }


    // ========================================================================
    //  Прямое преобразование байтов и строки (Binary <-> String)
    // ========================================================================

    bool base::EncodeBinary(const std::vector<uint8_t>& input, std::string& output)
    {
        // Копируем байты напрямую в строку без изменения их числовых значений.
        output.assign(input.begin(), input.end());
        // Прямое копирование всегда завершается успешно.
        return true;
    }

    bool base::DecodeBinary(const std::string& input, std::vector<uint8_t>& output)
    {
        // Копируем байты строки напрямую в выходной вектор uint8_t.
        output.assign(input.begin(), input.end());
        // Прямое копирование всегда завершается успешно.
        return true;
    }


    // ========================================================================
    //  Битовые алгоритмы (RFC 4648 и совместимые)
    // ========================================================================

    bool base::EncodeBase16(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем поток по 4 бита на символ, используя стандартный шестнадцатеричный алфавит (0-9, A-F).
        return InternalEncodeBitwise(input, output, BASE16_MAP, 4);
    }

    bool base::DecodeBase16(const std::string& input, std::vector<uint8_t>& output)
    {
        // Приводим входную строку к верхнему регистру для регистронезависимого декодирования и читаем по 4 бита.
        return InternalDecodeBitwise(ToAsciiUpper(input), output, BASE16_MAP, 4);
    }

    bool base::EncodeBase32(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем поток по 5 бит на символ, используя стандартный алфавит RFC 4648 Base32 (A-Z, 2-7).
        return InternalEncodeBitwise(input, output, BASE32_MAP, 5);
    }

    bool base::DecodeBase32(const std::string& input, std::vector<uint8_t>& output)
    {
        // Нормализуем регистр (a-z -> A-Z) и декодируем по 5 бит на символ с проверкой выравнивания '='.
        return InternalDecodeBitwise(ToAsciiUpper(input), output, BASE32_MAP, 5);
    }

    bool base::EncodeBase32Hex(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем поток по 5 бит на символ с расширенным Hex-алфавитом Base32 (0-9, A-V).
        return InternalEncodeBitwise(input, output, BASE32_HEX_MAP, 5);
    }

    bool base::DecodeBase32Hex(const std::string& input, std::vector<uint8_t>& output)
    {
        // Нормализуем регистр и декодируем по 5 бит с алфавитом Base32 Extended Hex.
        return InternalDecodeBitwise(ToAsciiUpper(input), output, BASE32_HEX_MAP, 5);
    }

    bool base::EncodeBase32Crockford(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем поток по 5 бит на символ, используя алфавит Crockford без неоднозначных букв.
        return InternalEncodeBitwise(input, output, BASE32_CROCKFORD_MAP, 5);
    }

    bool base::DecodeBase32Crockford(const std::string& input, std::vector<uint8_t>& output)
    {
        // Нормализуем вход (регистр, дефисы, I/L->1, O->0) и декодируем по 5 бит на символ.
        return InternalDecodeBitwise(NormalizeCrockford(input), output, BASE32_CROCKFORD_MAP, 5);
    }

    bool base::EncodeBase64(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем поток по 6 бит на символ, используя стандартный алфавит RFC 4648 Base64 (A-Z, a-z, 0-9, +, /).
        return InternalEncodeBitwise(input, output, BASE64_MAP, 6);
    }

    bool base::DecodeBase64(const std::string& input, std::vector<uint8_t>& output)
    {
        // Декодируем регистрозависимый Base64 по 6 бит на символ с проверкой корректности '='.
        return InternalDecodeBitwise(input, output, BASE64_MAP, 6);
    }

    bool base::EncodeBase64Url(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем поток по 6 бит на символ с URL-безопасным алфавитом ('-' и '_' вместо '+' и '/').
        return InternalEncodeBitwise(input, output, BASE64_URL_MAP, 6);
    }

    bool base::DecodeBase64Url(const std::string& input, std::vector<uint8_t>& output)
    {
        // Декодируем URL-безопасный Base64url по 6 бит на символ.
        return InternalDecodeBitwise(input, output, BASE64_URL_MAP, 6);
    }


    // ========================================================================
    //  Математические алгоритмы (перевод через BigInt)
    // ========================================================================

    bool base::EncodeBase26(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем массив байтов как большое число в системе счисления по основанию 26 (A-Z).
        return InternalEncodeBigInt(input, output, BASE26_MAP);
    }

    bool base::DecodeBase26(const std::string& input, std::vector<uint8_t>& output)
    {
        // Декодируем строку Base26 обратно в массив байтов через арифметику BigInt.
        return InternalDecodeBigInt(input, output, BASE26_MAP);
    }

    bool base::EncodeBase36(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем массив байтов в системе счисления по основанию 36 (0-9, A-Z).
        return InternalEncodeBigInt(input, output, BASE36_MAP);
    }

    bool base::DecodeBase36(const std::string& input, std::vector<uint8_t>& output)
    {
        // Приводим вход к верхнему регистру (Base36 регистронезависим) и декодируем через BigInt.
        return InternalDecodeBigInt(ToAsciiUpper(input), output, BASE36_MAP);
    }

    bool base::EncodeBase58Flickr(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем массив байтов в Base58 с алфавитом Flickr.
        return InternalEncodeBigInt(input, output, BASE58_FLICKR);
    }

    bool base::DecodeBase58Flickr(const std::string& input, std::vector<uint8_t>& output)
    {
        // Декодируем строку Base58 Flickr обратно в байты.
        return InternalDecodeBigInt(input, output, BASE58_FLICKR);
    }

    bool base::EncodeBase58Ripple(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем массив байтов в Base58 с алфавитом Ripple.
        return InternalEncodeBigInt(input, output, BASE58_RIPPLE);
    }

    bool base::DecodeBase58Ripple(const std::string& input, std::vector<uint8_t>& output)
    {
        // Декодируем строку Base58 Ripple обратно в байты.
        return InternalDecodeBigInt(input, output, BASE58_RIPPLE);
    }

    bool base::EncodeBase58Bitcoin(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем массив байтов в Base58 с алфавитом Bitcoin.
        return InternalEncodeBigInt(input, output, BASE58_BITCOIN);
    }

    bool base::DecodeBase58Bitcoin(const std::string& input, std::vector<uint8_t>& output)
    {
        // Декодируем строку Base58 Bitcoin обратно в байты.
        return InternalDecodeBigInt(input, output, BASE58_BITCOIN);
    }

    bool base::EncodeBase62(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем массив байтов в компактный Base62 (0-9, A-Z, a-z) через BigInt.
        return InternalEncodeBigInt(input, output, BASE62_MAP);
    }

    bool base::DecodeBase62(const std::string& input, std::vector<uint8_t>& output)
    {
        // Декодируем строку Base62 обратно в байты.
        return InternalDecodeBigInt(input, output, BASE62_MAP);
    }

    bool base::EncodeBase85Math(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем массив байтов в математический Base85 как единое большое число (BigInt).
        return InternalEncodeBigInt(input, output, BASE85_MATH_MAP);
    }

    bool base::DecodeBase85Math(const std::string& input, std::vector<uint8_t>& output)
    {
        // Декодируем строку математического Base85 обратно в байты через BigInt.
        return InternalDecodeBigInt(input, output, BASE85_MATH_MAP);
    }


    // ========================================================================
    //  Блочные и специализированные алгоритмы (QR, Z85, ASCII85, PDF)
    // ========================================================================

    bool base::EncodeBase45(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем входные данные блоками по 2 байта -> 3 символа по стандарту RFC 9285 (Base45).
        return InternalEncodeBlock45(input, output, BASE45_MAP);
    }

    bool base::DecodeBase45(const std::string& input, std::vector<uint8_t>& output)
    {
        // Декодируем блоки Base45 обратно в байты с проверкой переполнения 16-битных блоков.
        return InternalDecodeBlock45(input, output, BASE45_MAP);
    }

    bool base::EncodeBase85Z85(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем данные блоками по 4 байта -> 5 символов в алфавите Z85 (без сжатия 'z').
        return InternalEncodeBlock85(input, output, BASE85_Z85_MAP, false);
    }

    bool base::DecodeBase85Z85(const std::string& input, std::vector<uint8_t>& output)
    {
        // Декодируем блочный Z85 обратно в байты (сжатие 'z' в Z85 отключено).
        return InternalDecodeBlock85(input, output, BASE85_Z85_MAP, false);
    }

    bool base::EncodeBase85Ascii85(const std::vector<uint8_t>& input, std::string& output)
    {
        // Кодируем данные блоками в Adobe ASCII85 с включённым сжатием нулевых блоков в символ 'z'.
        return InternalEncodeBlock85(input, output, BASE85_ASCII85_MAP, true);
    }

    bool base::DecodeBase85Ascii85(const std::string& input, std::vector<uint8_t>& output)
    {
        // Декодируем Adobe ASCII85 обратно в байты с поддержкой символа 'z'.
        return InternalDecodeBlock85(input, output, BASE85_ASCII85_MAP, true);
    }

    bool base::EncodeBase85Pdf(const std::vector<uint8_t>& input, std::string& output)
    {
        // Сначала кодируем полезную нагрузку в стандартный Adobe ASCII85 во временную строку.
        std::string temp;
        if (InternalEncodeBlock85(input, temp, BASE85_ASCII85_MAP, true))
        {
            // Оборачиваем закодированное тело в обязательные PDF-маркеры "<~" и "~>".
            output = "<~" + temp + "~>";
            return true;
        }

        // При ошибке кодирования очищаем выходную строку и сообщаем о неудаче.
        output.clear();
        return false;
    }

    bool base::DecodeBase85Pdf(const std::string& input, std::vector<uint8_t>& output)
    {
        // Создаём представление строки для обрезки внешних пробельных символов ASCII без лишних копий.
        std::string_view cleanInput(input);

        // Обрезаем ведущие пробельные символы ASCII.
        while (!cleanInput.empty() && IsAsciiWhitespace(static_cast<unsigned char>(cleanInput.front())))
            cleanInput.remove_prefix(1);

        // Обрезаем хвостовые пробельные символы ASCII.
        while (!cleanInput.empty() && IsAsciiWhitespace(static_cast<unsigned char>(cleanInput.back())))
            cleanInput.remove_suffix(1);

        // Проверяем наличие корректной пары обрамляющих маркеров "<~...~>" без мусора снаружи.
        const bool hasOpen  = cleanInput.starts_with("<~");
        const bool hasClose = cleanInput.ends_with("~>");

        if (hasOpen && hasClose && cleanInput.size() >= 4)
        {
            // Извлекаем полезную нагрузку строго между открывающим "<~" и закрывающим "~>".
            cleanInput = cleanInput.substr(2, cleanInput.size() - 4);
            // Декодируем извлечённый блок как Adobe ASCII85.
            return InternalDecodeBlock85(std::string(cleanInput), output, BASE85_ASCII85_MAP, true);
        }

        // Если присутствует непарный маркер, перекрывающийся "<~>" или мусор за пределами маркеров — отклоняем.
        if (hasOpen || hasClose ||
            cleanInput.find("<~") != std::string_view::npos ||
            cleanInput.find("~>") != std::string_view::npos)
        {
            output.clear();
            return false;
        }

        // Если маркеров нет вовсе — декодируем строку как обычный Adobe ASCII85.
        return InternalDecodeBlock85(std::string(cleanInput), output, BASE85_ASCII85_MAP, true);
    }


    // ========================================================================
    //  Кодирование и декодирование PEM-блоков (сертификаты, ключи, CSR, CRL)
    // ========================================================================

    bool base::EncodePem(const std::vector<uint8_t>& derInput,
                         std::string& pemOutput,
                         const std::string& beginMarker,
                         const std::string& endMarker,
                         size_t lineLength)
    {
        // Проверяем, что оба маркера PEM заданы и не пустые.
        if (beginMarker.empty() || endMarker.empty())
        {
            pemOutput.clear();
            return false;
        }

        // Кодируем бинарные данные (DER) в сплошную строку Base64.
        std::string b64;
        if (!EncodeBase64(derInput, b64))
        {
            pemOutput.clear();
            return false;
        }

        // Очищаем выходную строку и оцениваем итоговый размер с учётом маркеров и переносов строк.
        pemOutput.clear();
        const size_t newlineCount = (lineLength > 0 && !b64.empty())
            ? ((b64.size() + lineLength - 1) / lineLength)
            : (b64.empty() ? 0 : 1);
        pemOutput.reserve(beginMarker.size() + endMarker.size() + b64.size() + newlineCount + 4);

        // Записываем заголовочный маркер PEM и перенос строки.
        pemOutput.append(beginMarker);
        pemOutput.push_back('\n');

        // Разбиваем Base64 на строки фиксированной длины (по стандарту RFC 7468 — 64 символа).
        if (!b64.empty())
        {
            if (lineLength == 0)
            {
                // Если перенос отключён, записываем всё тело Base64 одной строкой.
                pemOutput.append(b64);
                pemOutput.push_back('\n');
            }
            else
            {
                // Последовательно выводим фрагменты длиной не более lineLength символов.
                for (size_t offset = 0; offset < b64.size(); offset += lineLength)
                {
                    pemOutput.append(b64, offset, lineLength);
                    pemOutput.push_back('\n');
                }
            }
        }

        // Записываем завершающий маркер PEM и финальный перевод строки.
        pemOutput.append(endMarker);
        pemOutput.push_back('\n');

        // PEM-блок успешно сформирован.
        return true;
    }

    bool base::DecodePem(const std::string& pemInput,
                         std::vector<uint8_t>& derOutput,
                         const std::string& beginMarker,
                         const std::string& endMarker)
    {
        // Проверяем, что маркеры не пустые.
        if (beginMarker.empty() || endMarker.empty())
        {
            derOutput.clear();
            return false;
        }

        // Ищем позицию открывающего маркера PEM во входной строке.
        const size_t beginPos = pemInput.find(beginMarker);
        if (beginPos == std::string::npos)
        {
            derOutput.clear();
            return false;
        }

        // Вычисляем позицию сразу после открывающего маркера.
        const size_t bodyStart = beginPos + beginMarker.size();

        // Ищем позицию закрывающего маркера строго после открывающего.
        const size_t endPos = pemInput.find(endMarker, bodyStart);
        if (endPos == std::string::npos)
        {
            derOutput.clear();
            return false;
        }

        // Извлекаем Base64-содержимое между маркерами и декодируем его в бинарный буфер.
        const std::string body = pemInput.substr(bodyStart, endPos - bodyStart);
        return DecodeBase64(body, derOutput);
    }
}
