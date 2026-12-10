#include "Base.h"
#include "private/PrivateBase.hpp"


namespace other::crypt
{
    namespace
    {
        // Локально-независимо преобразует латинские строчные буквы ASCII ('a'..'z') в верхний регистр.
        std::string ToAsciiUpper(const std::string& input)
        {
            // Копируем исходную строку, чтобы преобразовать её без изменения входного параметра.
            std::string normalized = input;
            for (char& ch : normalized)
            {
                // Проверяем диапазон строчных латинских букв ASCII напрямую (без зависимости от локали).
                if (ch >= 'a' && ch <= 'z')
                    ch = static_cast<char>(ch - ('a' - 'A'));
            }
            return normalized;
        }

        // Нормализует строку Base32 Crockford: приводит к верхнему регистру, удаляет '-' и мапит I/L->1, O->0.
        std::string NormalizeCrockford(const std::string& input)
        {
            // Резервируем буфер под нормализованную строку.
            std::string normalized;
            normalized.reserve(input.size());

            for (char ch : input)
            {
                // Игнорируем дефисы-разделители, допускаемые спецификацией Crockford Base32.
                if (ch == '-')
                    continue;

                // Приводим строчные латинские буквы ASCII к верхнему регистру.
                if (ch >= 'a' && ch <= 'z')
                    ch = static_cast<char>(ch - ('a' - 'A'));

                // Заменяем визуально неоднозначные символы согласно спецификации Crockford.
                if (ch == 'I' || ch == 'L')
                    ch = '1';
                else if (ch == 'O')
                    ch = '0';

                // Добавляем нормализованный символ в выходную строку.
                normalized.push_back(ch);
            }

            return normalized;
        }
    }

    bool base::Encode(const std::vector<uint8_t>& input, std::string& output, const BaseType& typeId)
    {
        switch (typeId)
        {
        case BaseType::BASE_BINARY:
            output.assign(input.begin(), input.end());
            return true;

        case BaseType::BASE16:             return InternalEncodeBitwise(input, output, BASE16_MAP, 4);
        case BaseType::BASE26:             return InternalEncodeBigInt (input, output, BASE26_MAP);
        case BaseType::BASE32:             return InternalEncodeBitwise(input, output, BASE32_MAP, 5);
        case BaseType::BASE32_HEX:         return InternalEncodeBitwise(input, output, BASE32_HEX_MAP, 5);
        case BaseType::BASE32_CROCKFORD:   return InternalEncodeBitwise(input, output, BASE32_CROCKFORD_MAP, 5);
        case BaseType::BASE36:             return InternalEncodeBigInt (input, output, BASE36_MAP);
        case BaseType::BASE45:             return InternalEncodeBlock45(input, output, BASE45_MAP);
        case BaseType::BASE58_FLICKR:      return InternalEncodeBigInt (input, output, BASE58_FLICKR);
        case BaseType::BASE58_RIPPLE:      return InternalEncodeBigInt (input, output, BASE58_RIPPLE);
        case BaseType::BASE58_BITCOIN:     return InternalEncodeBigInt (input, output, BASE58_BITCOIN);
        case BaseType::BASE62:             return InternalEncodeBigInt (input, output, BASE62_MAP);
        case BaseType::BASE64:             return InternalEncodeBitwise(input, output, BASE64_MAP, 6);
        case BaseType::BASE64_URL:         return InternalEncodeBitwise(input, output, BASE64_URL_MAP, 6);
        case BaseType::BASE85_MATH:        return InternalEncodeBigInt (input, output, BASE85_MATH_MAP);
        case BaseType::BASE85_Z85:         return InternalEncodeBlock85(input, output, BASE85_Z85_MAP, false);
        case BaseType::BASE85_ASCII85:     return InternalEncodeBlock85(input, output, BASE85_ASCII85_MAP, true);
        case BaseType::BASE85_PDF:
        {
            std::string temp;
            if (InternalEncodeBlock85(input, temp, BASE85_ASCII85_MAP, true))
            {
                output = "<~" + temp + "~>";
                return true;
            }
            output.clear();
            return false;
        }
        case BaseType::BASE_NULL:
        default:
            output.clear();
            return false;
        }
    }

    bool base::Decode(const std::string& input, std::vector<uint8_t>& output, const BaseType& typeId)
    {
        switch (typeId)
        {
        case BaseType::BASE_BINARY:
            output.assign(input.begin(), input.end());
            return true;

        // Регистронезависимое декодирование для Base16, Base32, Base32Hex и Base36.
        case BaseType::BASE16:             return InternalDecodeBitwise(ToAsciiUpper(input), output, BASE16_MAP, 4);
        case BaseType::BASE26:             return InternalDecodeBigInt (input, output, BASE26_MAP);
        case BaseType::BASE32:             return InternalDecodeBitwise(ToAsciiUpper(input), output, BASE32_MAP, 5);
        case BaseType::BASE32_HEX:         return InternalDecodeBitwise(ToAsciiUpper(input), output, BASE32_HEX_MAP, 5);
        // Декодирование Crockford с нормализацией регистра, дефисов и неоднозначных символов (I/L->1, O->0).
        case BaseType::BASE32_CROCKFORD:   return InternalDecodeBitwise(NormalizeCrockford(input), output, BASE32_CROCKFORD_MAP, 5);
        case BaseType::BASE36:             return InternalDecodeBigInt (ToAsciiUpper(input), output, BASE36_MAP);
        case BaseType::BASE45:             return InternalDecodeBlock45(input, output, BASE45_MAP);
        case BaseType::BASE58_FLICKR:      return InternalDecodeBigInt (input, output, BASE58_FLICKR);
        case BaseType::BASE58_RIPPLE:      return InternalDecodeBigInt (input, output, BASE58_RIPPLE);
        case BaseType::BASE58_BITCOIN:     return InternalDecodeBigInt (input, output, BASE58_BITCOIN);
        case BaseType::BASE62:             return InternalDecodeBigInt (input, output, BASE62_MAP);
        case BaseType::BASE64:             return InternalDecodeBitwise(input, output, BASE64_MAP, 6);
        case BaseType::BASE64_URL:         return InternalDecodeBitwise(input, output, BASE64_URL_MAP, 6);
        case BaseType::BASE85_MATH:        return InternalDecodeBigInt (input, output, BASE85_MATH_MAP);
        case BaseType::BASE85_Z85:         return InternalDecodeBlock85(input, output, BASE85_Z85_MAP, false);
        case BaseType::BASE85_ASCII85:     return InternalDecodeBlock85(input, output, BASE85_ASCII85_MAP, true);
        case BaseType::BASE85_PDF:
        {
            // Создаём представление строки для обрезки внешних пробельных символов ASCII.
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
                // Извлекаем полезную нагрузку строго между "<~" и "~>".
                cleanInput = cleanInput.substr(2, cleanInput.size() - 4);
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

            // Если маркеров нет вовсе — декодируем как обычный ASCII85.
            return InternalDecodeBlock85(std::string(cleanInput), output, BASE85_ASCII85_MAP, true);
        }
        case BaseType::BASE_NULL:
        default:
            output.clear();
            return false;
        }
    }
}
