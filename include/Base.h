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
 
#ifndef LIBOTHER_CRYPT_BASE_H
#define LIBOTHER_CRYPT_BASE_H

#include "Define.h"


namespace other::crypt::base
{
    ///////////////////////////////////////////////////////////////////////
    ///       ПРЯМОЕ ПРЕОБРАЗОВАНИЕ БАЙТОВ И СТРОКИ (BINARY <-> STRING) ///
    ///////////////////////////////////////////////////////////////////////

    /**
     * @brief Преобразует массив байтов в строку без изменения содержимого (1 к 1).
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Результирующая строка с теми же байтами.
     * @return Всегда `true`.
     * @note Предыдущее содержимое `output` перезаписывается.
     */
    bool EncodeBinary(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Преобразует строку в массив байтов без изменения содержимого (1 к 1).
     * @param [in]  input  Входная строка.
     * @param [out] output Результирующий массив байтов.
     * @return Всегда `true`.
     * @note Предыдущее содержимое `output` перезаписывается.
     */
    bool DecodeBinary(const std::string& input, std::vector<uint8_t>& output);


    ///////////////////////////////////////////////////////////////////////
    ///          БИТОВЫЕ АЛГОРИТМЫ (RFC 4648 И СОВМЕСТИМЫЕ)             ///
    ///////////////////////////////////////////////////////////////////////

    /**
     * @brief Кодирует бинарные данные в Base16 (шестнадцатеричный формат Hex, верхний регистр).
     * @details Каждый байт (8 бит) разбивается на две 4-битные группы и представляется
     *          двумя символами из алфавита `0-9`, `A-F` (RFC 4648).
     * @param [in]  input  Входной массив байтов для кодирования.
     * @param [out] output Строка с закодированным результатом в верхнем регистре.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase16(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку Base16 (Hex) обратно в массив байтов.
     * @details Поддерживает регистронезависимый ввод (`a-f` и `A-F`) и игнорирует
     *          пробельные символы ASCII.
     * @param [in]  input  Входная строка в формате Base16.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при недопустимых символах или длине.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase16(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в стандартный Base32 (RFC 4648).
     * @details Группирует входной поток по 5 бит с использованием алфавита `A-Z`, `2-7`
     *          и дополнением символами `'='` до кратности 8 символов.
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка с закодированным результатом Base32.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase32(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку стандартного Base32 (RFC 4648) в массив байтов.
     * @details Поддерживает регистронезависимый ввод и проверяет корректность выравнивания `'='`.
     * @param [in]  input  Входная строка Base32.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при ошибке формата.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase32(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в Base32 Extended Hex Alphabet (RFC 4648).
     * @details Использует алфавит `0-9`, `A-V`, сохраняющий лексикографический порядок сортировки.
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка с закодированным результатом Base32Hex.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase32Hex(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку Base32 Extended Hex (RFC 4648) в массив байтов.
     * @details Поддерживает регистронезависимый ввод и проверяет корректность выравнивания `'='`.
     * @param [in]  input  Входная строка Base32Hex.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при ошибке формата.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase32Hex(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в человеко-ориентированный Base32 Crockford.
     * @details Исключает визуально похожие символы (`I`, `L`, `O`, `U`) для снижения ошибок ручного ввода.
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка с закодированным результатом Base32 Crockford.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase32Crockford(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку Base32 Crockford в массив байтов.
     * @details Выполняет нормализацию по спецификации Crockford: регистронезависимость,
     *          игнорирование дефисов `'-'` и автоматическую замену `I`/`L` -> `1`, `O` -> `0`.
     * @param [in]  input  Входная строка Base32 Crockford.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при ошибке формата.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase32Crockford(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в стандартный Base64 (RFC 4648).
     * @details Группирует данные по 6 бит с алфавитом `A-Z`, `a-z`, `0-9`, `+`, `/`
     *          и выравниванием `'='` до кратности 4 символов.
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка с закодированным результатом Base64.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase64(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку стандартного Base64 (RFC 4648) в массив байтов.
     * @details Игнорирует пробельные символы ASCII (включая переносы строк) и проверяет padding `'='`.
     * @param [in]  input  Входная строка Base64.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при ошибке формата.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase64(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в URL-безопасный Base64url (RFC 4648).
     * @details Использует символы `'-'` и `'_'` вместо `'+'` и `'/'`, безопасен для URL и имён файлов.
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка с закодированным результатом Base64url.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase64Url(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку URL-безопасного Base64url (RFC 4648) в массив байтов.
     * @param [in]  input  Входная строка Base64url.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при ошибке формата.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase64Url(const std::string& input, std::vector<uint8_t>& output);


    ///////////////////////////////////////////////////////////////////////
    ///         МАТЕМАТИЧЕСКИЕ АЛГОРИТМЫ (ПЕРЕВОД ЧЕРЕЗ BIGINT)         ///
    ///////////////////////////////////////////////////////////////////////

    /**
     * @brief Кодирует бинарные данные в алфавитный Base26 (`A-Z`) через BigInt.
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка в кодировке Base26.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase26(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку Base26 (`A-Z`) в массив байтов через BigInt.
     * @param [in]  input  Входная строка Base26.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при недопустимых символах.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase26(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в буквенно-цифровой Base36 (`0-9`, `A-Z`) через BigInt.
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка в кодировке Base36.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase36(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку Base36 в массив байтов (регистронезависимо).
     * @param [in]  input  Входная строка Base36 (`0-9`, `a-z`/`A-Z`).
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при недопустимых символах.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase36(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в Base58 (алфавит Flickr).
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка в кодировке Base58 Flickr.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase58Flickr(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку Base58 (алфавит Flickr) в массив байтов.
     * @param [in]  input  Входная строка Base58 Flickr.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при недопустимых символах.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase58Flickr(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в Base58 (алфавит Ripple).
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка в кодировке Base58 Ripple.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase58Ripple(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку Base58 (алфавит Ripple) в массив байтов.
     * @param [in]  input  Входная строка Base58 Ripple.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при недопустимых символах.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase58Ripple(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в Base58 (алфавит Bitcoin).
     * @details Исключает неоднозначные символы `0`, `O`, `I`, `l`.
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка в кодировке Base58 Bitcoin.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase58Bitcoin(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку Base58 (алфавит Bitcoin) в массив байтов.
     * @param [in]  input  Входная строка Base58 Bitcoin.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при недопустимых символах.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase58Bitcoin(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в компактный Base62 (`0-9`, `A-Z`, `a-z`) без спецсимволов.
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка в кодировке Base62.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase62(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку Base62 в массив байтов.
     * @param [in]  input  Входная строка Base62.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при недопустимых символах.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase62(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в математический Base85 (BigInt).
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка в кодировке Base85 Math.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase85Math(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку математического Base85 (BigInt) в массив байтов.
     * @param [in]  input  Входная строка Base85 Math.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при недопустимых символах.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase85Math(const std::string& input, std::vector<uint8_t>& output);


    ///////////////////////////////////////////////////////////////////////
    ///    БЛОЧНЫЕ И СПЕЦИАЛИЗИРОВАННЫЕ АЛГОРИТМЫ (QR, Z85, ASCII85)    ///
    ///////////////////////////////////////////////////////////////////////

    /**
     * @brief Кодирует бинарные данные в Base45 (RFC 9285, используется в QR-кодах).
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка в кодировке Base45.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase45(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку Base45 (RFC 9285) в массив байтов.
     * @param [in]  input  Входная строка Base45.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при ошибке формата или переполнении блока.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase45(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в блочный Base85 Z85 (ZeroMQ).
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка в кодировке Z85.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase85Z85(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку Base85 Z85 (ZeroMQ) в массив байтов.
     * @param [in]  input  Входная строка Z85.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при ошибке формата.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase85Z85(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в Adobe ASCII85 с поддержкой сжатия нулевых блоков (`'z'`).
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка в кодировке ASCII85.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase85Ascii85(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку Adobe ASCII85 в массив байтов.
     * @param [in]  input  Входная строка ASCII85.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при ошибке формата.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase85Ascii85(const std::string& input, std::vector<uint8_t>& output);

    /**
     * @brief Кодирует бинарные данные в PDF ASCII85 с обрамлением маркерами `<~ ... ~>`.
     * @param [in]  input  Входной массив байтов.
     * @param [out] output Строка в формате `<~...~>`.
     * @return `true` при успешном кодировании, `false` при ошибке.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodeBase85Pdf(const std::vector<uint8_t>& input, std::string& output);

    /**
     * @brief Декодирует строку PDF ASCII85 (с маркерами `<~ ... ~>` или без них) в массив байтов.
     * @details Обрезает внешние пробельные символы ASCII и отклоняет непарные маркеры или мусор снаружи.
     * @param [in]  input  Входная строка PDF ASCII85.
     * @param [out] output Декодированный массив байтов (очищается при ошибке).
     * @return `true` при успешном декодировании, `false` при ошибке маркеров или данных.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodeBase85Pdf(const std::string& input, std::vector<uint8_t>& output);


    ///////////////////////////////////////////////////////////////////////
    ///      КОДИРОВАНИЕ И ДЕКОДИРОВАНИЕ PEM-БЛОКОВ (RFC 7468)          ///
    ///////////////////////////////////////////////////////////////////////

    /**
     * @brief Кодирует бинарные данные (обычно DER) в текстовый формат PEM (Base64 с маркерами).
     * @details Формирует блок вида:
     *          `<beginMarker>\n<Base64 строками по lineLength символов>\n<endMarker>\n`.
     *          В качестве маркеров удобно передавать макросы `PEM_BEGIN_*` и `PEM_END_*`.
     * @param [in]  derInput    Входные бинарные данные (например, DER-сертификат или ключ).
     * @param [out] pemOutput   Результирующая строка в формате PEM.
     * @param [in]  beginMarker Начальный маркер (например, `PEM_BEGIN_CERTIFICATE`).
     * @param [in]  endMarker   Конечный маркер (например, `PEM_END_CERTIFICATE`).
     * @param [in]  lineLength  Максимальная длина строки Base64 (по стандарту RFC 7468 — `64`; `0` — без переносов).
     * @return `true` при успешном формировании PEM, `false` если маркеры пустые или не удалось кодирование.
     * @note Предыдущее содержимое `output` перезаписывается; при некорректных параметрах возвращает `false`.
     */
    bool EncodePem(const std::vector<uint8_t>& derInput, std::string& pemOutput, const std::string& beginMarker, const std::string& endMarker, size_t lineLength = 64);

    /**
     * @brief Извлекает и декодирует бинарные данные (DER) из текстового блока PEM.
     * @details Ищет пару маркеров `beginMarker` и `endMarker`, извлекает Base64-содержимое между ними
     *          (игнорируя переносы строк и пробелы) и декодирует его в массив байтов.
     * @param [in]  pemInput    Входная строка, содержащая PEM-блок.
     * @param [out] derOutput   Декодированный массив байтов (очищается при ошибке).
     * @param [in]  beginMarker Ожидаемый начальный маркер (например, `PEM_BEGIN_CERTIFICATE`).
     * @param [in]  endMarker   Ожидаемый конечный маркер (например, `PEM_END_CERTIFICATE`).
     * @return `true` при успешном декодировании, `false` если маркеры не найдены или Base64 некорректен.
     * @note При ошибке формата или недопустимом символе возвращает `false` без выбрасывания исключений.
     */
    bool DecodePem(const std::string& pemInput, std::vector<uint8_t>& derOutput, const std::string& beginMarker, const std::string& endMarker);

    namespace PEM
    {
        ///////////////////////////////////////////////////////////////////////////
        ///    СТРОКОВЫЕ МАКРОСЫ PEM-ЗАГОЛОВКОВ И ФУТЕРОВ (RFC 7468 / OPENSSH)  ///
        ///////////////////////////////////////////////////////////////////////////

        /// @brief Маркер стандартного сертификата X.509 (RFC 7468).
        inline const std::string PEM_BEGIN_CERTIFICATE                 = "-----BEGIN CERTIFICATE-----";
        inline const std::string PEM_END_CERTIFICATE                   = "-----END CERTIFICATE-----";

        /// @brief Маркер сертификата X.509 (устаревший вариант OpenSSL).
        inline const std::string PEM_BEGIN_X509_CERTIFICATE            = "-----BEGIN X509 CERTIFICATE-----";
        inline const std::string PEM_END_X509_CERTIFICATE              = "-----END X509 CERTIFICATE-----";

        /// @brief Маркер доверенного сертификата X.509 с метаданными OpenSSL.
        inline const std::string PEM_BEGIN_TRUSTED_CERTIFICATE         = "-----BEGIN TRUSTED CERTIFICATE-----";
        inline const std::string PEM_END_TRUSTED_CERTIFICATE           = "-----END TRUSTED CERTIFICATE-----";

        /// @brief Маркер атрибутного сертификата X.509 (RFC 5755 / RFC 7468).
        inline const std::string PEM_BEGIN_ATTRIBUTE_CERTIFICATE       = "-----BEGIN ATTRIBUTE CERTIFICATE-----";
        inline const std::string PEM_END_ATTRIBUTE_CERTIFICATE         = "-----END ATTRIBUTE CERTIFICATE-----";

        /// @brief Маркер запроса на подпись сертификата PKCS#10 / CSR (RFC 7468).
        inline const std::string PEM_BEGIN_CERTIFICATE_REQUEST         = "-----BEGIN CERTIFICATE REQUEST-----";
        inline const std::string PEM_END_CERTIFICATE_REQUEST           = "-----END CERTIFICATE REQUEST-----";

        /// @brief Маркер CSR (устаревший вариант Microsoft / OpenSSL).
        inline const std::string PEM_BEGIN_NEW_CERTIFICATE_REQUEST     = "-----BEGIN NEW CERTIFICATE REQUEST-----";
        inline const std::string PEM_END_NEW_CERTIFICATE_REQUEST       = "-----END NEW CERTIFICATE REQUEST-----";

        /// @brief Маркер списка отозванных сертификатов X.509 CRL (RFC 7468).
        inline const std::string PEM_BEGIN_X509_CRL                    = "-----BEGIN X509 CRL-----";
        inline const std::string PEM_END_X509_CRL                      = "-----END X509 CRL-----";

        /// @brief Маркер незашифрованного закрытого ключа PKCS#8 (RFC 7468).
        inline const std::string PEM_BEGIN_PRIVATE_KEY                 = "-----BEGIN PRIVATE KEY-----";
        inline const std::string PEM_END_PRIVATE_KEY                   = "-----END PRIVATE KEY-----";

        /// @brief Маркер зашифрованного закрытого ключа PKCS#8 (RFC 7468).
        inline const std::string PEM_BEGIN_ENCRYPTED_PRIVATE_KEY       = "-----BEGIN ENCRYPTED PRIVATE KEY-----";
        inline const std::string PEM_END_ENCRYPTED_PRIVATE_KEY         = "-----END ENCRYPTED PRIVATE KEY-----";

        /// @brief Маркер закрытого ключа RSA в формате PKCS#1.
        inline const std::string PEM_BEGIN_RSA_PRIVATE_KEY             = "-----BEGIN RSA PRIVATE KEY-----";
        inline const std::string PEM_END_RSA_PRIVATE_KEY               = "-----END RSA PRIVATE KEY-----";

        /// @brief Маркер закрытого ключа эллиптической кривой (SEC1 / RFC 5915).
        inline const std::string PEM_BEGIN_EC_PRIVATE_KEY              = "-----BEGIN EC PRIVATE KEY-----";
        inline const std::string PEM_END_EC_PRIVATE_KEY                = "-----END EC PRIVATE KEY-----";

        /// @brief Маркер закрытого ключа DSA (OpenSSL).
        inline const std::string PEM_BEGIN_DSA_PRIVATE_KEY             = "-----BEGIN DSA PRIVATE KEY-----";
        inline const std::string PEM_END_DSA_PRIVATE_KEY               = "-----END DSA PRIVATE KEY-----";

        /// @brief Маркер закрытого ключа в формате OpenSSH.
        inline const std::string PEM_BEGIN_OPENSSH_PRIVATE_KEY         = "-----BEGIN OPENSSH PRIVATE KEY-----";
        inline const std::string PEM_END_OPENSSH_PRIVATE_KEY           = "-----END OPENSSH PRIVATE KEY-----";

        /// @brief Маркер открытого ключа SubjectPublicKeyInfo / X.509 (RFC 7468).
        inline const std::string PEM_BEGIN_PUBLIC_KEY                  = "-----BEGIN PUBLIC KEY-----";
        inline const std::string PEM_END_PUBLIC_KEY                    = "-----END PUBLIC KEY-----";

        /// @brief Маркер открытого ключа RSA в формате PKCS#1.
        inline const std::string PEM_BEGIN_RSA_PUBLIC_KEY              = "-----BEGIN RSA PUBLIC KEY-----";
        inline const std::string PEM_END_RSA_PUBLIC_KEY                = "-----END RSA PUBLIC KEY-----";

        /// @brief Маркер открытого ключа SSH2 (RFC 4716).
        inline const std::string PEM_BEGIN_SSH2_PUBLIC_KEY             = "---- BEGIN SSH2 PUBLIC KEY ----";
        inline const std::string PEM_END_SSH2_PUBLIC_KEY               = "---- END SSH2 PUBLIC KEY ----";

        /// @brief Маркер контейнера PKCS#7 (цепочки сертификатов, подписи).
        inline const std::string PEM_BEGIN_PKCS7                       = "-----BEGIN PKCS7-----";
        inline const std::string PEM_END_PKCS7                         = "-----END PKCS7-----";

        /// @brief Маркер сообщения CMS (Cryptographic Message Syntax, RFC 7468).
        inline const std::string PEM_BEGIN_CMS                         = "-----BEGIN CMS-----";
        inline const std::string PEM_END_CMS                           = "-----END CMS-----";

        /// @brief Маркер параметров Диффи–Хеллмана (DH Parameters).
        inline const std::string PEM_BEGIN_DH_PARAMETERS               = "-----BEGIN DH PARAMETERS-----";
        inline const std::string PEM_END_DH_PARAMETERS                 = "-----END DH PARAMETERS-----";

        /// @brief Маркер параметров эллиптической кривой (EC Parameters).
        inline const std::string PEM_BEGIN_EC_PARAMETERS               = "-----BEGIN EC PARAMETERS-----";
        inline const std::string PEM_END_EC_PARAMETERS                 = "-----END EC PARAMETERS-----";

        /// @brief Маркер параметров DSA (DSA Parameters).
        inline const std::string PEM_BEGIN_DSA_PARAMETERS              = "-----BEGIN DSA PARAMETERS-----";
        inline const std::string PEM_END_DSA_PARAMETERS                = "-----END DSA PARAMETERS-----";
    }
}

#endif // LIBOTHER_CRYPT_BASE_H
