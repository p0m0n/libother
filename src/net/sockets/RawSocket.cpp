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
 
#include "RawSocket.h"


namespace other::net::sockets
{
    ///////////////////////////////////////////////////////////////////////////
    ///            КОНСТРУКТОРЫ И УПРАВЛЕНИЕ ЖИЗНЕННЫМ ЦИКЛОМ               ///
    ///////////////////////////////////////////////////////////////////////////

    RawSocket::RawSocket() noexcept
        : _socket() // Прямая инициализация пустого сокета без лишнего временного объекта.
    {
    }

    RawSocket::RawSocket(int protocol, int family) noexcept
        : _socket(family, SOCK_RAW, protocol) // Создаём сырой сокет ОС напрямую через конструктор Socket.
    {
        // Если создание не удалось (например, SOCK_EACCES / SOCK_EPERM без прав root/Administrator),
        // НЕ перезаписываем GET_NET_ERROR(), чтобы вызывающий код получил точную причину отказа ОС.
    }

    RawSocket::RawSocket(Socket&& socket) noexcept
        : _socket(std::move(socket)) // Забираем владение готовым объектом Socket через перемещение.
    {
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            СОСТОЯНИЕ И ДОСТУП К БАЗОВОМУ СОКЕТУ                     ///
    ///////////////////////////////////////////////////////////////////////////

    Socket& RawSocket::SockInternal() noexcept
    {
        return _socket;
    }

    const Socket& RawSocket::SockInternal() const noexcept
    {
        return _socket;
    }

    bool RawSocket::IsCreated() const noexcept
    {
        return _socket.IsCreated();
    }

    bool RawSocket::IsClosed() const noexcept
    {
        return _socket.IsClosed();
    }

    int RawSocket::AddressFamily() const noexcept
    {
        return _socket.AddressFamily();
    }

    int RawSocket::ProtocolType() const noexcept
    {
        return _socket.ProtocolType();
    }

    bool RawSocket::Bind(const std::string& localIp, int port)
    {
        // Делегируем привязку базовому сокету (он проверяет IsCreated(), диапазон порта и семейства адресов).
        return _socket.Bind(localIp, port);
    }

    bool RawSocket::Close(int timeout) noexcept
    {
        return _socket.Close(timeout);
    }

    bool RawSocket::Dispose() noexcept
    {
        return _socket.Dispose();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            ОПЦИИ СЫРОГО СОКЕТА, TTL, ТАЙМАУТЫ И POLL                ///
    ///////////////////////////////////////////////////////////////////////////

    bool RawSocket::SetHeaderIncluded(bool enabled) noexcept
    {
        // Если сокет не создан — фиксируем SOCK_EBADF и возвращаем false.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return false;
        }

        const int optval = enabled ? 1 : 0;
        const int family = _socket.AddressFamily();

        if (family == AF_INET)
        {
            // Для IPv4 используем стандартную опцию IP_HDRINCL на уровне IPPROTO_IP.
            return (::setsockopt(_socket.SockHandle(),
                                 IPPROTO_IP,
                                 IP_HDRINCL,
                                 reinterpret_cast<const char*>(&optval),
                                 sizeof(optval)) != SOCKET_ERROR);
        }

        if (family == AF_INET6)
        {
#ifdef IPV6_HDRINCL
            // Для IPv6 используем опцию IPV6_HDRINCL на уровне IPPROTO_IPV6 (если поддерживается ОС).
            return (::setsockopt(_socket.SockHandle(),
                                 IPPROTO_IPV6,
                                 IPV6_HDRINCL,
                                 reinterpret_cast<const char*>(&optval),
                                 sizeof(optval)) != SOCKET_ERROR);
#else
            // На системах без поддержки IPV6_HDRINCL возвращаем стандартный код неподдерживаемой опции.
            SET_NET_ERROR(SOCK_ENOPROTOOPT);
            return false;
#endif
        }

        // Неподдерживаемое семейство адресов.
        SET_NET_ERROR(SOCK_EAFNOSUPPORT);
        return false;
    }

    bool RawSocket::IsHeaderIncluded() const noexcept
    {
        // Проверяем валидность дескриптора сокета.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return false;
        }

        int optval       = 0;
        socklen_t optlen = sizeof(optval);
        const int family = _socket.AddressFamily();

        if (family == AF_INET)
        {
            // Запрашиваем текущее состояние IP_HDRINCL у ядра ОС.
            if (::getsockopt(_socket.SockHandle(),
                             IPPROTO_IP,
                             IP_HDRINCL,
                             reinterpret_cast<char*>(&optval),
                             &optlen) == SOCKET_ERROR)
            {
                return false;
            }
            return optval != 0;
        }

        if (family == AF_INET6)
        {
#ifdef IPV6_HDRINCL
            // Запрашиваем текущее состояние IPV6_HDRINCL для IPv6.
            if (::getsockopt(_socket.SockHandle(),
                             IPPROTO_IPV6,
                             IPV6_HDRINCL,
                             reinterpret_cast<char*>(&optval),
                             &optlen) == SOCKET_ERROR)
            {
                return false;
            }
            return optval != 0;
#else
            SET_NET_ERROR(SOCK_ENOPROTOOPT);
            return false;
#endif
        }

        SET_NET_ERROR(SOCK_EAFNOSUPPORT);
        return false;
    }

    bool RawSocket::SetReceiveAll(bool enabled) noexcept
    {
        // Проверяем, что сокет открыт.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return false;
        }

#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        // На Windows включаем/выключаем режим SIO_RCVALL через WSAIoctl.
        DWORD flag          = enabled ? RCVALL_ON : RCVALL_OFF;
        DWORD bytesReturned = 0;
        return (::WSAIoctl(_socket.SockHandle(),
                           SIO_RCVALL,
                           &flag,
                           sizeof(flag),
                           nullptr,
                           0,
                           &bytesReturned,
                           nullptr,
                           nullptr) != SOCKET_ERROR);
#else
        // На Linux ioctl SIO_RCVALL отсутствует (для полного перехвата используется AF_PACKET).
        LIBOTHER_UNUSED(enabled);
        SET_NET_ERROR(SOCK_ENOPROTOOPT);
        return false;
#endif
    }

    bool RawSocket::SetBindToDevice(const std::string& interfaceName) noexcept
    {
        // Проверяем валидность дескриптора сокета.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return false;
        }

        // Имя сетевого интерфейса не может быть пустым.
        if (interfaceName.empty())
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return false;
        }

#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        // На Windows опция SO_BINDTODEVICE отсутствует (для выбора интерфейса используется Bind(localIp)).
        SET_NET_ERROR(SOCK_ENOPROTOOPT);
        return false;
#else
        // На Linux привязываем сокет к конкретному сетевому интерфейсу (например, "eth0" или "lo").
        return (::setsockopt(_socket.SockHandle(),
                             SOL_SOCKET,
                             SO_BINDTODEVICE,
                             interfaceName.c_str(),
                             static_cast<socklen_t>(interfaceName.size() + 1)) != SOCKET_ERROR);
#endif
    }

    bool RawSocket::SetTtl(short value)
    {
        return _socket.SetTtl(value);
    }

    short RawSocket::GetTtl() const
    {
        return _socket.GetTtl();
    }

    int RawSocket::SetRecvTimeout(int timeoutMs) noexcept
    {
        return _socket.SetRecvTimeout(timeoutMs);
    }

    int RawSocket::SetSendTimeout(int timeoutMs) noexcept
    {
        return _socket.SetSendTimeout(timeoutMs);
    }

    bool RawSocket::PollRead(long timeoutMs) const noexcept
    {
        return _socket.PollRead(timeoutMs);
    }

    bool RawSocket::PollWrite(long timeoutMs) const noexcept
    {
        return _socket.PollWrite(timeoutMs);
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            ОТПРАВКА И ПРИЁМ СЫРЫХ ПАКЕТОВ                           ///
    ///////////////////////////////////////////////////////////////////////////

    int RawSocket::SendTo(const uint8_t* data, size_t size, const std::string& destIp, int destPort, uint32_t scopeId)
    {
        // Проверяем, открыт ли дескриптор сокета.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return -1;
        }

        // Валидируем буфер, размер (защита от переполнения int) и диапазон порта (0..65535).
        if ((size > 0 && data == nullptr) ||
            size > static_cast<size_t>(std::numeric_limits<int>::max()) ||
            destPort < 0 || destPort > 65535 ||
            destIp.empty())
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return -1;
        }

        sockaddr_storage destAddr{};
        socklen_t addrLen = 0;
        int parsedFamily  = 0;

        // Пытаемся разобрать destIp как числовой IPv4-адрес.
        auto* addr4 = reinterpret_cast<sockaddr_in*>(&destAddr);
        if (::inet_pton(AF_INET, destIp.c_str(), &(addr4->sin_addr)) == 1)
        {
            addr4->sin_family = AF_INET;
            addr4->sin_port   = ::htons(static_cast<uint16_t>(destPort));
            addrLen           = sizeof(sockaddr_in);
            parsedFamily      = AF_INET;
        }
        else
        {
            // Если не IPv4 — пробуем разобрать как числовой IPv6-адрес.
            auto* addr6 = reinterpret_cast<sockaddr_in6*>(&destAddr);
            if (::inet_pton(AF_INET6, destIp.c_str(), &(addr6->sin6_addr)) == 1)
            {
                addr6->sin6_family   = AF_INET6;
                addr6->sin6_port     = ::htons(static_cast<uint16_t>(destPort));
                addr6->sin6_scope_id = scopeId;
                addrLen              = sizeof(sockaddr_in6);
                parsedFamily         = AF_INET6;
            }
            else
            {
                // Некорректный формат IP-адреса: выставляем SOCK_EINVAL без вывода в std::cout.
                SET_NET_ERROR(SOCK_EINVAL);
                return -1;
            }
        }

        // Проверяем, совпадает ли версия IP-адреса с семейством созданного сокета.
        const int sockFamily = _socket.AddressFamily();
        if (sockFamily != 0 && sockFamily != parsedFamily)
        {
            SET_NET_ERROR(SOCK_EAFNOSUPPORT);
            return -1;
        }

        // На Linux добавляем MSG_NOSIGNAL, чтобы исключить сигнал SIGPIPE.
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        constexpr int sendFlags = 0;
#else
        constexpr int sendFlags = MSG_NOSIGNAL;
#endif

        // Для 0-байтной отправки с data == nullptr передаём адрес фиктивного байта на стеке (избегаем nullptr в ::sendto).
        const char emptyByte   = 0;
        const char* payloadPtr = (size == 0 && data == nullptr) ? &emptyByte : reinterpret_cast<const char*>(data);

        // Отправляем пакет, автоматически повторяя системный вызов при прерывании сигналом EINTR.
        while (true)
        {
            const int bytesSent = static_cast<int>(::sendto(
                _socket.SockHandle(),
                payloadPtr,
                static_cast<int>(size),
                sendFlags,
                reinterpret_cast<const sockaddr*>(&destAddr),
                addrLen));

            if (bytesSent >= 0)
            {
                // Учитываем успешно отправленные байты в статистике базового сокета.
                if (bytesSent > 0)
                    _socket.RecordBytesSent(static_cast<size_t>(bytesSent));
                return bytesSent;
            }

            if (GET_NET_ERROR() == SOCK_EINTR)
            {
                continue;
            }

            return -1;
        }
    }

    int RawSocket::SendTo(const std::vector<uint8_t>& data, const std::string& destIp, int destPort, uint32_t scopeId)
    {
        return SendTo(data.data(), data.size(), destIp, destPort, scopeId);
    }

    int RawSocket::RecvFrom(uint8_t* buffer, size_t size, std::string& senderIp)
    {
        // Сразу очищаем senderIp, чтобы при ошибке в нём не остался адрес от предыдущего пакета.
        senderIp.clear();

        // Проверяем, что сокет открыт.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return -1;
        }

        // Проверяем валидность приёмного буфера и отсутствие переполнения int.
        if (buffer == nullptr || size == 0 ||
            size > static_cast<size_t>(std::numeric_limits<int>::max()))
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return -1;
        }

        sockaddr_storage senderAddr{};
        socklen_t addrLen = sizeof(senderAddr);

        // Читаем очередной сырой пакет, прозрачно повторяя вызов при EINTR.
        int bytesReceived = -1;
        while (true)
        {
            addrLen       = sizeof(senderAddr);
            bytesReceived = static_cast<int>(::recvfrom(
                _socket.SockHandle(),
                reinterpret_cast<char*>(buffer),
                static_cast<int>(size),
                0,
                reinterpret_cast<sockaddr*>(&senderAddr),
                &addrLen));

            if (bytesReceived >= 0)
            {
                // Учитываем успешно принятые байты в статистике базового сокета.
                if (bytesReceived > 0)
                    _socket.RecordBytesRecv(static_cast<size_t>(bytesReceived));
                break;
            }

            if (GET_NET_ERROR() == SOCK_EINTR)
            {
                continue;
            }

            return -1;
        }

        // Преобразуем адрес отправителя в строку для любого успешно принятого пакета (включая 0-байтный).
        char ipStr[INET6_ADDRSTRLEN]{};
        const char* formatted = nullptr;

        if (senderAddr.ss_family == AF_INET)
        {
            const auto* addr4 = reinterpret_cast<const sockaddr_in*>(&senderAddr);
            formatted         = ::inet_ntop(AF_INET, &(addr4->sin_addr), ipStr, sizeof(ipStr));
        }
        else if (senderAddr.ss_family == AF_INET6)
        {
            const auto* addr6 = reinterpret_cast<const sockaddr_in6*>(&senderAddr);
            formatted         = ::inet_ntop(AF_INET6, &(addr6->sin6_addr), ipStr, sizeof(ipStr));
        }

        // Записываем строку только при успешном форматировании inet_ntop.
        if (formatted != nullptr)
        {
            senderIp = formatted;
        }

        return bytesReceived;
    }

    int RawSocket::RecvFrom(std::vector<uint8_t>& buffer, std::string& senderIp)
    {
        return RecvFrom(buffer.data(), buffer.size(), senderIp);
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            СЕТЕВЫЕ УТИЛИТЫ ДЛЯ СЫРЫХ ПАКЕТОВ                        ///
    ///////////////////////////////////////////////////////////////////////////

    uint16_t RawSocket::CalculateChecksum(const uint8_t* data, size_t size) noexcept
    {
        // Для пустых или нулевых данных возвращаем 0.
        if (data == nullptr || size == 0)
        {
            return 0;
        }

        // Используем 64-битный аккумулятор, чтобы исключить переполнение на буферах больше 128 КБ.
        uint64_t sum = 0;
        size_t index = 0;

        // Суммируем 16-битные слова в сетевом порядке байтов (big-endian), чтобы результат не зависел от endianness и выравнивания указателя data.
        while (index + 1 < size)
        {
            const uint16_t word = static_cast<uint16_t>(
                (static_cast<uint16_t>(data[index]) << 8U) |
                static_cast<uint16_t>(data[index + 1]));
            sum   += word;
            index += 2;
        }

        // Если длина буфера нечётная — дополняем последний байт нулевым младшим байтом (RFC 1071).
        if (index < size)
        {
            sum += static_cast<uint16_t>(static_cast<uint16_t>(data[index]) << 8U);
        }

        // Складываем переполнения из старших битов обратно в младшие 16 бит (one's complement carry).
        while ((sum >> 16U) != 0)
        {
            sum = (sum & 0xFFFFULL) + (sum >> 16U);
        }

        // Возвращаем побитовую инверсию (дополнение до единицы) в порядке байтов хоста.
        return static_cast<uint16_t>(~sum & 0xFFFFULL);
    }

    bool RawSocket::VerifyChecksum(const uint8_t* data, size_t size) noexcept
    {
        // Для валидного пакета, уже содержащего контрольную сумму, повторный расчёт RFC 1071 даёт 0.
        if (data == nullptr || size == 0)
        {
            return false;
        }

        return CalculateChecksum(data, size) == 0;
    }

    size_t RawSocket::GetIPv4HeaderLength(const uint8_t* packet, size_t size) noexcept
    {
        // Минимальная длина IPv4-заголовка — 20 байтов.
        if (packet == nullptr || size < 20)
        {
            return 0;
        }

        // Старшие 4 бита первого байта должны хранить версию протокола IP = 4.
        const uint8_t version = static_cast<uint8_t>((packet[0] >> 4U) & 0x0FU);
        if (version != 4)
        {
            return 0;
        }

        // Младшие 4 бита первого байта — длина заголовка IHL в 32-битных словах (от 5 до 15 -> 20..60 байтов).
        const size_t headerLen = static_cast<size_t>(packet[0] & 0x0FU) * 4U;
        if (headerLen < 20 || headerLen > size)
        {
            return 0;
        }

        return headerLen;
    }

    // Формирует подробный текстовый дамп состояния RawSocket в виде строки.
    std::string RawSocket::Dump() const
    {
        std::ostringstream stream;
        stream << "=== RawSocket Dump ===\n";
        stream << _socket.Dump();
         return stream.str();
    }
}
