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
 
#ifndef LIBOTHER_NET_RAW_SOCKET_H
#define LIBOTHER_NET_RAW_SOCKET_H


#include "Socket.h"


namespace other::net::sockets
{
    /**
     * @class RawSocket
     * @brief Кроссплатформенная RAII-обёртка над сырым сокетом (`SOCK_RAW`) с поддержкой IPv4 и IPv6.
     *
     * Позволяет работать напрямую на сетевом уровне: отправлять и принимать IP-пакеты,
     * пакеты ICMP / ICMPv6 (например, для `ping` / `traceroute`) и кастомные протоколы.
     *
     * **Владение и жизненный цикл:**
     * Эксклюзивно владеет базовым объектом `Socket` (копирование запрещено, поддерживается перемещение).
     * При уничтожении объекта системный дескриптор автоматически закрывается.
     *
     * **Привилегии ОС:**
     * Создание сырого сокета (`SOCK_RAW`) требует прав администратора (`Administrator` на Windows,
     * `root` или `CAP_NET_RAW` на Linux). При недостатке прав `IsCreated()` вернёт `false`,
     * а в `GET_NET_ERROR()` сохранится `SOCK_EACCES` или `SOCK_EPERM`.
     *
     * **Обработка ошибок и потокобезопасность:**
     * Сетевые сбои не выбрасывают исключений — методы возвращают `-1` / `false`, а код ошибки
     * сохраняется в `GET_NET_ERROR()`. Исключение `std::bad_alloc` возможно только при выделении
     * памяти под `std::string`. Синхронизацию при многопоточном доступе обеспечивает вызывающий код.
     */
    class RawSocket
    {
    private:
        Socket _socket; ///< Базовый системный сокет ОС (`SOCK_RAW`) под управлением RAII.

    public:
        ///////////////////////////////////////////////////////////////////////
        ///            КОНСТРУКТОРЫ, ПЕРЕМЕЩЕНИЕ И ДЕСТРУКТОР               ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Создаёт пустой (неоткрытый) объект `RawSocket` без системных вызовов.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        RawSocket() noexcept;

        /**
         * @brief Создаёт новый системный сырой сокет (`SOCK_RAW`) для заданного протокола и семейства адресов.
         * @param [in] protocol Номер транспортного/сетевого протокола (например, `IPPROTO_ICMP`, `IPPROTO_ICMPV6`, `IPPROTO_RAW`).
         * @param [in] family   Семейство адресов (`AF_INET` для IPv4 по умолчанию или `AF_INET6` для IPv6).
         * @note При отказе ОС (например, нет прав `root`/`Administrator`) `IsCreated()` вернёт `false`,
         *       а исходный код ошибки ОС (`SOCK_EACCES` / `SOCK_EPERM`) сохранится в `GET_NET_ERROR()`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        explicit RawSocket(int protocol, int family = AF_INET) noexcept;

        /**
         * @brief Принимает под управление уже созданный объект `Socket` через перемещение.
         * @param [in,out] socket Перемещаемый объект `Socket` (после вызова исходный `socket` становится пустым).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        explicit RawSocket(Socket&& socket) noexcept;

        /**
         * @brief Деструктор: автоматически закрывает открытый сырой сокет через RAII-деструктор `Socket`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        ~RawSocket() noexcept = default;

        // Копирование запрещено: одним дескриптором сырого сокета может владеть только один объект.
        RawSocket(const RawSocket&) = delete;
        RawSocket& operator=(const RawSocket&) = delete;
        /**
         * @brief Конструктор перемещения: переносит владение базовым сырым сокетом из `other`.
         * @param [in,out] other Перемещаемый объект `RawSocket`; после перемещения становится закрытым.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        RawSocket(RawSocket&& other) noexcept = default;
        /**
         * @brief Оператор перемещающего присваивания: закрывает текущий сокет и переносит ресурсы из `other`.
         * @param [in,out] other Перемещаемый объект `RawSocket`; после перемещения становится закрытым.
         * @return Ссылка на текущий объект (`*this`).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        RawSocket& operator=(RawSocket&& other) noexcept = default;


        ///////////////////////////////////////////////////////////////////////
        ///            СОСТОЯНИЕ И ДОСТУП К БАЗОВОМУ СОКЕТУ                 ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Предоставляет неконстантный доступ к внутреннему объекту `Socket`.
         * @warning Прямое изменение низкоуровневых параметров сокета может повлиять на поведение `RawSocket`.
         * @return Ссылка на базовый объект `Socket`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        Socket& SockInternal() noexcept;

        /**
         * @brief Предоставляет константный доступ к внутреннему объекту `Socket`.
         * @return Константная ссылка на базовый объект `Socket`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        const Socket& SockInternal() const noexcept;

        /**
         * @brief Проверяет, создан ли и открыт ли системный дескриптор сырого сокета.
         * @return `true`, если дескриптор валиден; иначе `false`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool IsCreated() const noexcept;

        /**
         * @brief Проверяет, закрыт ли сырой сокет (или ещё не создавался).
         * @return `true`, если сокет закрыт; `false`, если открыт.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool IsClosed() const noexcept;

        /**
         * @brief Возвращает семейство адресов сырого сокета (`AF_INET`, `AF_INET6` или `0`).
         * @return Константа семейства адресов или `0` для пустого сокета.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int AddressFamily() const noexcept;

        /**
         * @brief Возвращает протокол сырого сокета (`IPPROTO_ICMP`, `IPPROTO_RAW` и т.д. или `0`).
         * @return Код протокола или `0` для пустого сокета.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int ProtocolType() const noexcept;

        /**
         * @brief Привязывает сырой сокет к конкретному локальному IP-адресу и порту (обычно `0`).
         * @param [in] localIp Локальный IP-адрес интерфейса (например, `"127.0.0.1"`, `"192.168.1.10"` или `""`).
         * @param [in] port    Локальный порт (`0..65535`; для сырых сокетов обычно `0`).
         * @return `true` при успешной привязке; `false` при ошибке (код в `GET_NET_ERROR()`).
         * @throws std::bad_alloc При нехватке памяти внутри `Socket::Bind()`.
         */
        bool Bind(const std::string& localIp, int port = 0);

        /**
         * @brief Закрывает сырой сокет с опциональным таймаутом `SO_LINGER`.
         * @param [in] timeout Время ожидания в миллисекундах (`<= 0` — немедленное закрытие; по умолчанию `0`).
         * @return `true` при успешном закрытии; `false`, если сокет уже закрыт или произошла ошибка ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool Close(int timeout = 0) noexcept;

        /**
         * @brief Полностью закрывает сокет и сбрасывает его внутреннее состояние и статистику.
         * @return `true` при успехе (включая уже закрытый сокет); `false` при ошибке закрытия ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool Dispose() noexcept;


        ///////////////////////////////////////////////////////////////////////
        ///            ОПЦИИ СЫРОГО СОКЕТА, TTL, ТАЙМАУТЫ И POLL            ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Включает или отключает ручное формирование IP-заголовка в отправляемых пакетах.
         *
         * Для `AF_INET` управляет опцией `IP_HDRINCL` (`IPPROTO_IP`);
         * для `AF_INET6` — опцией `IPV6_HDRINCL` (`IPPROTO_IPV6`), если поддерживается ОС.
         * @param [in] enabled `true` — пользовательский буфер уже содержит IP-заголовок; `false` — заголовок строит ОС.
         * @return `true` при успехе; `false` при закрытом сокете (`SOCK_EBADF`), неподдерживаемой опции или ошибке ОС.
         * @note Требует прав администратора (на Windows без повышения прав вернёт `false` с ошибкой `SOCK_EACCES` / `10013`).
         */
        bool SetHeaderIncluded(bool enabled) noexcept;

        /**
         * @brief Проверяет, включён ли режим ручного формирования IP-заголовка (`IP_HDRINCL` / `IPV6_HDRINCL`).
         * @return `true`, если опция активна; `false`, если отключена, сокет закрыт или произошла ошибка ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool IsHeaderIncluded() const noexcept;

        /**
         * @brief Включает или отключает приём всех IP-пакетов на привязанном интерфейсе (`SIO_RCVALL` на Windows).
         *
         * Перед вызовом на Windows сокет должен быть привязан к локальному IP-адресу интерфейса через `Bind()`.
         * На Linux всегда возвращает `false` и выставляет `SOCK_ENOPROTOOPT` (на Linux для сниффинга используется `AF_PACKET`).
         * @param [in] enabled `true` — включить `RCVALL_ON`; `false` — выключить `RCVALL_OFF`.
         * @return `true` при успехе на Windows; `false` при ошибке, закрытом сокете или на Linux.
         * @note Требует прав администратора (на Windows без повышения прав вернёт `false` с ошибкой `SOCK_EACCES` / `10013`).
         */
        bool SetReceiveAll(bool enabled) noexcept;

        /**
         * @brief Привязывает сырой сокет к конкретному сетевому интерфейсу по имени (`SO_BINDTODEVICE` на Linux).
         *
         * На Windows всегда возвращает `false` и выставляет `SOCK_ENOPROTOOPT` (на Windows используйте `Bind(localIp)`).
         * @param [in] interfaceName Имя сетевого интерфейса Linux (например, `"eth0"`, `"lo"`, `"wlan0"`).
         * @return `true` при успехе на Linux; `false` при пустом имени (`SOCK_EINVAL`), ошибке ОС или на Windows.
         * @note Требует прав `root` или `CAP_NET_RAW` на Linux (на Windows всегда возвращает `false` с `SOCK_ENOPROTOOPT`).
         */
        bool SetBindToDevice(const std::string& interfaceName) noexcept;

        /**
         * @brief Устанавливает TTL / Hop Limit (`0..255`) для исходящих пакетов (полезно для `traceroute`).
         * @param [in] value Новое значение TTL (`0..255`).
         * @return `true` при успехе; `false` при некорректном значении, закрытом сокете или ошибке ОС.
         * @note Исключения не выбрасывает.
         */
        bool SetTtl(short value);

        /**
         * @brief Возвращает текущее значение TTL / Hop Limit (`0..255`) или `-1` при ошибке.
         * @return Текущий TTL (`0..255`) либо `-1` при закрытом сокете или ошибке ОС.
         * @note Исключения не выбрасывает.
         */
        short GetTtl() const;

        /**
         * @brief Задаёт таймаут ожидания приёма (`SO_RCVTIMEO`) в миллисекундах.
         * @param [in] timeoutMs Таймаут в мс (`-1` или `0` — бесконечно; `1..499` поднимаются до `500` мс в `Socket`).
         * @return `0` при успехе; `-1` при ошибке или неверном аргументе.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int SetRecvTimeout(int timeoutMs) noexcept;

        /**
         * @brief Задаёт таймаут ожидания отправки (`SO_SNDTIMEO`) в миллисекундах.
         * @param [in] timeoutMs Таймаут в мс (`-1` или `0` — бесконечно; `1..499` поднимаются до `500` мс в `Socket`).
         * @return `0` при успехе; `-1` при ошибке или неверном аргументе.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int SetSendTimeout(int timeoutMs) noexcept;

        /**
         * @brief Проверяет через `poll`/`WSAPoll`, готов ли сырой сокет к чтению пакета.
         * @param [in] timeoutMs Время ожидания в миллисекундах (`0` — мгновенная проверка; `< 0` — бесконечно).
         * @return `true`, если есть входящий пакет; `false` при таймауте, закрытом сокете или ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool PollRead(long timeoutMs = 0) const noexcept;

        /**
         * @brief Проверяет через `poll`/`WSAPoll`, готов ли сырой сокет к отправке пакета без блокировки.
         * @param [in] timeoutMs Время ожидания в миллисекундах (`0` — мгновенная проверка; `< 0` — бесконечно).
         * @return `true`, если сокет готов к отправке; `false` при таймауте, закрытом сокете или ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool PollWrite(long timeoutMs = 0) const noexcept;


        ///////////////////////////////////////////////////////////////////////
        ///            ОТПРАВКА И ПРИЁМ СЫРЫХ ПАКЕТОВ                       ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Отправляет сырой пакет по числовому IPv4- или IPv6-адресу назначения.
         *
         * Автоматически определяет версию адреса (`AF_INET` / `AF_INET6`) и проверяет её совместимость
         * с семейством созданного сокета (`AddressFamily()`). На Linux повторяет вызов при `SOCK_EINTR`
         * и добавляет флаг `MSG_NOSIGNAL`.
         * @param [in] data     Указатель на буфер с байтами пакета (может быть `nullptr` только при `size == 0`).
         * @param [in] size     Размер пакета в байтах (`<= INT_MAX`).
         * @param [in] destIp   Числовой IP-адрес получателя (например, `"127.0.0.1"` или `"::1"`).
         * @param [in] destPort Порт назначения (`0..65535`; для сырых сокетов обычно `0`).
         * @param [in] scopeId  Идентификатор интерфейса (`sin6_scope_id`) для IPv6 Link-Local адресов (по умолчанию `0`).
         * @return Число фактически отправленных байтов (`>= 0`) при успехе; `-1` при ошибке (код в `GET_NET_ERROR()`).
         * @note Исключения не выбрасывает.
         */
        int SendTo(const uint8_t* data, size_t size, const std::string& destIp, int destPort = 0, uint32_t scopeId = 0);

        /**
         * @brief Удобная перегрузка: отправляет сырой пакет из `std::vector<uint8_t>`.
         * @param [in] data     Вектор байтов пакета.
         * @param [in] destIp   Числовой IPv4/IPv6-адрес получателя.
         * @param [in] destPort Порт назначения (`0..65535`; по умолчанию `0`).
         * @param [in] scopeId  Идентификатор интерфейса для IPv6 Link-Local (по умолчанию `0`).
         * @return Число отправленных байтов (`>= 0`) или `-1` при ошибке.
         * @note Исключения не выбрасывает.
         */
        int SendTo(const std::vector<uint8_t>& data, const std::string& destIp, int destPort = 0, uint32_t scopeId = 0);

        /**
         * @brief Принимает сырой пакет в указанный буфер и записывает числовой IP-адрес отправителя.
         *
         * Перед чтением очищает `senderIp`. На Linux автоматически повторяет вызов при `SOCK_EINTR`.
         * Для IPv4 `SOCK_RAW` принятый буфер начинается с IPv4-заголовка (его длину можно узнать через `GetIPv4HeaderLength()`).
         * @param [out] buffer   Буфер для записи входящего пакета (не может быть `nullptr`).
         * @param [in]  size     Размер буфера в байтах (`> 0` и `<= INT_MAX`).
         * @param [out] senderIp Принимает числовой IPv4- или IPv6-адрес отправителя (или `""` при ошибке).
         * @return Число принятых байтов (`>= 0`) при успехе; `-1` при ошибке или неверных аргументах (код в `GET_NET_ERROR()`).
         * @throws std::bad_alloc При нехватке памяти для записи строки `senderIp`.
         */
        int RecvFrom(uint8_t* buffer, size_t size, std::string& senderIp);

        /**
         * @brief Принимает сырой пакет в предварительно выделенный `std::vector<uint8_t>`.
         * @param [out] buffer   Непустой вектор-буфер (его текущий `size()` задаёт максимальный размер пакета).
         * @param [out] senderIp Принимает числовой IPv4- или IPv6-адрес отправителя (или `""` при ошибке).
         * @return Число принятых байтов (`>= 0`) при успехе; `-1` при ошибке или пустом `buffer` (`SOCK_EINVAL`).
         * @throws std::bad_alloc При нехватке памяти для записи строки `senderIp`.
         */
        int RecvFrom(std::vector<uint8_t>& buffer, std::string& senderIp);


        ///////////////////////////////////////////////////////////////////////
        ///            СЕТЕВЫЕ УТИЛИТЫ ДЛЯ СЫРЫХ ПАКЕТОВ                    ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Вычисляет стандартную 16-битную контрольную сумму Интернета по RFC 1071 (IPv4, ICMP, ICMPv6).
         *
         * Не зависит от порядка байтов процессора: суммирует 16-битные слова в big-endian (сетевом порядке)
         * и возвращает результат в порядке байтов хоста (`uint16_t`). При записи в заголовок пакета
         * используйте `htons(checksum)` (или раскладывайте старший/младший байты вручную).
         * @param [in] data Указатель на буфер пакета/заголовка (при `nullptr` или `size == 0` возвращает `0`).
         * @param [in] size Длина данных в байтах (поддерживаются чётные и нечётные размеры).
         * @return 16-битная контрольная сумма RFC 1071 в порядке байтов хоста (`0` при валидной проверке готового пакета).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        static uint16_t CalculateChecksum(const uint8_t* data, size_t size) noexcept;

        /**
         * @brief Проверяет корректность контрольной суммы RFC 1071 готового пакета/заголовка.
         * @param [in] data Указатель на буфер пакета, уже содержащий поле контрольной суммы.
         * @param [in] size Размер буфера в байтах (`> 0`).
         * @return `true`, если контрольная сумма корректна (`CalculateChecksum == 0`); иначе `false`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        static bool VerifyChecksum(const uint8_t* data, size_t size) noexcept;

        /**
         * @brief Извлекает и валидирует длину IPv4-заголовка (поле IHL * 4) из принятого сырого пакета.
         *
         * Полезно после `RecvFrom()` на IPv4 `SOCK_RAW`, чтобы безопасно перейти к полезной нагрузке (например, ICMP).
         * @param [in] packet Указатель на начало сырого IPv4-пакета.
         * @param [in] size   Общая длина принятого пакета в байтах.
         * @return Длина IPv4-заголовка в байтах (`20..60`, не превышающая `size`); `0`, если пакет некорректен или усечён.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        static size_t GetIPv4HeaderLength(const uint8_t* packet, size_t size) noexcept;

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

#endif // LIBOTHER_NET_RAW_SOCKET_H
