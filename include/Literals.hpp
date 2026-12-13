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
 
#ifndef LIBOTHER_LITERALS_HPP
#define LIBOTHER_LITERALS_HPP

#include "DateTime.h"
#include "Base.h"


namespace other::literals
{
    ///////////////////////////////////////////////////////////////////////////
    ///        ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ КОДИРОВАНИЯ / ДЕКОДИРОВАНИЯ          ///
    ///////////////////////////////////////////////////////////////////////////

    namespace detail
    {
        /// @brief Тип указателя на функцию кодирования из `other::crypt::base`.
        using EncodeFunc = bool(*)(const std::vector<uint8_t>&, std::string&);

        /// @brief Тип указателя на функцию декодирования из `other::crypt::base`.
        using DecodeFunc = bool(*)(const std::string&, std::vector<uint8_t>&);

        /**
         * @brief Кодирует строковый литерал с помощью переданной функции кодирования Base-N.
         * @param [in] str     Указатель на байты исходного литерала.
         * @param [in] len     Длина литерала в байтах.
         * @param [in] encoder Указатель на функцию кодирования (например, `EncodeBase64`).
         * @return Закодированная строка.
         * @throws std::invalid_argument Если кодирование завершилось ошибкой.
         */
        inline std::string EncodeLiteral(const char* str, std::size_t len, EncodeFunc encoder)
        {
            const auto* bytes = reinterpret_cast<const uint8_t*>(str);
            std::vector<uint8_t> input(bytes, bytes + len);
            std::string result;
            if (!encoder || !encoder(input, result))
                throw std::invalid_argument("Failed to encode literal");
            return result;
        }

        /**
         * @brief Декодирует строковый литерал с помощью переданной функции декодирования Base-N.
         * @param [in] str     Указатель на символы закодированного литерала.
         * @param [in] len     Длина литерала в символах.
         * @param [in] decoder Указатель на функцию декодирования (например, `DecodeBase64`).
         * @return Декодированный массив байтов.
         * @throws std::invalid_argument Если входная строка некорректна для данного формата.
         */
        inline std::vector<uint8_t> DecodeLiteral(const char* str, std::size_t len, DecodeFunc decoder)
        {
            std::string input(str, len);
            std::vector<uint8_t> result;
            if (!decoder || !decoder(input, result))
                throw std::invalid_argument("Failed to decode literal");
            return result;
        }
    }

    ///////////////////////////////////////////////////////////////////////////
    ///               ЛИТЕРАЛЫ ДАТЫ И ВРЕМЕНИ (DATETIME)                    ///
    ///////////////////////////////////////////////////////////////////////////

    /**
     * @brief Форматирует текущее локальное время по заданному шаблону.
     * @param [in] str Указатель на строку формата `DateTime::ToString()` (пустая строка соответствует `"G"`).
     * @param [in] len Длина строки формата в байтах.
     * @return Отформатированная строка даты и времени.
     * @note Использует текущее системное время в момент вызова литерала.
     */
    inline std::string operator""_dnow(const char* str, std::size_t len)
    {
        return time::DateTime::Now().ToString(std::string(str, len));
    }

    /**
     * @brief Форматирует текущее время UTC по заданному шаблону.
     * @param [in] str Указатель на строку формата `DateTime::ToString()` (пустая строка соответствует `"G"`).
     * @param [in] len Длина строки формата в байтах.
     * @return Отформатированная строка даты и времени.
     * @note Использует текущее системное время в момент вызова литерала.
     */
    inline std::string operator""_dutc(const char* str, std::size_t len)
    {
        return time::DateTime::UtcNow().ToString(std::string(str, len));
    }

    ///////////////////////////////////////////////////////////////////////////
    ///               ЛИТЕРАЛЫ БАЗОВЫХ КОДИРОВОК (BASE-N)                   ///
    ///////////////////////////////////////////////////////////////////////////

    /**
     * @brief Прямое преобразование литерала в строку (`EncodeBinary`).
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_bts(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBinary);
    }

    /**
     * @brief Прямое преобразование литерала в массив байтов (`DecodeBinary`).
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_stb(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBinary);
    }

    /**
     * @brief Кодирует строковый литерал в Base16 (Hex).
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b16e(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase16);
    }

    /**
     * @brief Декодирует строковый литерал Base16 (Hex) в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b16d(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase16);
    }

    /**
     * @brief Кодирует строковый литерал в Base26.
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b26e(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase26);
    }

    /**
     * @brief Декодирует строковый литерал Base26 в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b26d(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase26);
    }

    /**
     * @brief Кодирует строковый литерал в Base32 (RFC 4648).
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b32e(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase32);
    }

    /**
     * @brief Декодирует строковый литерал Base32 (RFC 4648) в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b32d(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase32);
    }

    /**
     * @brief Кодирует строковый литерал в Base32 Extended Hex.
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b32e_hex(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase32Hex);
    }

    /**
     * @brief Декодирует строковый литерал Base32 Extended Hex в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b32d_hex(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase32Hex);
    }

    /**
     * @brief Кодирует строковый литерал в Base32 Crockford.
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b32e_crockford(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase32Crockford);
    }

    /**
     * @brief Декодирует строковый литерал Base32 Crockford в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b32d_crockford(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase32Crockford);
    }

    /**
     * @brief Кодирует строковый литерал в Base36.
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b36e(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase36);
    }

    /**
     * @brief Декодирует строковый литерал Base36 в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b36d(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase36);
    }

    /**
     * @brief Кодирует строковый литерал в Base45 (QR-коды).
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b45e(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase45);
    }

    /**
     * @brief Декодирует строковый литерал Base45 в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b45d(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase45);
    }

    /**
     * @brief Кодирует строковый литерал в Base58 Bitcoin.
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b58e_btc(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase58Bitcoin);
    }

    /**
     * @brief Декодирует строковый литерал Base58 Bitcoin в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b58d_btc(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase58Bitcoin);
    }

    /**
     * @brief Кодирует строковый литерал в Base58 Flickr.
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b58e_flickr(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase58Flickr);
    }

    /**
     * @brief Декодирует строковый литерал Base58 Flickr в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b58d_flickr(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase58Flickr);
    }

    /**
     * @brief Кодирует строковый литерал в Base58 Ripple.
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b58e_ripple(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase58Ripple);
    }

    /**
     * @brief Декодирует строковый литерал Base58 Ripple в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b58d_ripple(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase58Ripple);
    }

    /**
     * @brief Кодирует строковый литерал в Base62.
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b62e(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase62);
    }

    /**
     * @brief Декодирует строковый литерал Base62 в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b62d(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase62);
    }

    /**
     * @brief Кодирует строковый литерал в Base64 (RFC 4648).
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b64e(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase64);
    }

    /**
     * @brief Декодирует строковый литерал Base64 (RFC 4648) в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b64d(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase64);
    }

    /**
     * @brief Кодирует строковый литерал в Base64url (URL-безопасный).
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b64e_url(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase64Url);
    }

    /**
     * @brief Декодирует строковый литерал Base64url в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b64d_url(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase64Url);
    }

    /**
     * @brief Кодирует строковый литерал в математический Base85 (BigInt).
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b85e_math(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase85Math);
    }

    /**
     * @brief Декодирует строковый литерал математического Base85 в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b85d_math(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase85Math);
    }

    /**
     * @brief Кодирует строковый литерал в Base85 Z85 (ZeroMQ).
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b85e_z85(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase85Z85);
    }

    /**
     * @brief Декодирует строковый литерал Base85 Z85 в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b85d_z85(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase85Z85);
    }

    /**
     * @brief Кодирует строковый литерал в Adobe ASCII85.
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b85e_ascii85(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase85Ascii85);
    }

    /**
     * @brief Декодирует строковый литерал Adobe ASCII85 в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b85d_ascii85(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase85Ascii85);
    }

    /**
     * @brief Кодирует строковый литерал в PDF ASCII85 (`<~...~>`).
     * @param [in] str Указатель на исходные байты строкового литерала.
     * @param [in] len Длина литерала в байтах.
     * @return Закодированная строка.
     * @throws std::invalid_argument Если кодирование завершилось ошибкой.
     * @note Обёртка над `detail::EncodeLiteral()`.
     */
    inline std::string operator""_b85e_pdf(const char* str, std::size_t len)
    {
        return detail::EncodeLiteral(str, len, crypt::base::EncodeBase85Pdf);
    }

    /**
     * @brief Декодирует строковый литерал PDF ASCII85 (`<~...~>`) в массив байтов.
     * @param [in] str Указатель на символы закодированного строкового литерала.
     * @param [in] len Длина литерала в символах.
     * @return Декодированный массив байтов `std::vector<uint8_t>`.
     * @throws std::invalid_argument Если строка содержит недопустимые символы или нарушает формат.
     * @note Обёртка над `detail::DecodeLiteral()`.
     */
    inline std::vector<uint8_t> operator""_b85d_pdf(const char* str, std::size_t len)
    {
        return detail::DecodeLiteral(str, len, crypt::base::DecodeBase85Pdf);
    }
}

#endif // LIBOTHER_LITERALS_HPP
