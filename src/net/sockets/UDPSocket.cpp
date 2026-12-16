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

#include "UDPSocket.h"


namespace other::net::sockets
{
    namespace
    {
        // Удаляет регистронезависимый префикс IPv4-mapped IPv6 ("::ffff:" / "::FFFF:"),
        // в том числе у адресов в квадратных скобках "[::ffff:a.b.c.d]".
        std::string StripIPv4MappedPrefix(std::string address)
        {
            // Проверяем, обёрнут ли IPv6-адрес в квадратные скобки (формат Socket::LocalAddress/RemoteAddress).
            const bool hasBrackets = (address.size() >= 2 && address.front() == '[' && address.back() == ']');
            // Получаем срез без внешних скобок для анализа префикса.
            const std::string_view view = hasBrackets
                ? std::string_view(address).substr(1, address.size() - 2)
                : std::string_view(address);

            // Префикс "::ffff:" занимает ровно 7 символов; проверяем без учёта регистра.
            constexpr std::string_view mappedPrefix = "::ffff:";
            if (view.size() > mappedPrefix.size() &&
                view[0] == ':' && view[1] == ':' &&
                (view[2] == 'f' || view[2] == 'F') &&
                (view[3] == 'f' || view[3] == 'F') &&
                (view[4] == 'f' || view[4] == 'F') &&
                (view[5] == 'f' || view[5] == 'F') &&
                view[6] == ':')
            {
                // Возвращаем чистый IPv4-адрес без префикса и без квадратных скобок.
                return std::string(view.substr(mappedPrefix.size()));
            }

            // Для обычных IPv4- и чистых IPv6-адресов оставляем строку без изменений.
            return address;
        }
    } // anonymous namespace

    //////////////////////////////////////////////////////////////////////
    ///                  Конструкторы и деструктор                     ///
    //////////////////////////////////////////////////////////////////////
    UDPSocket::UDPSocket(int port, const std::string& address, int family) : _socket(family, SOCK_DGRAM, IPPROTO_UDP)
    {
        // Если ОС не смогла создать UDP-сокет, выходим сразу — код ошибки уже сохранён в GET_NET_ERROR().
        if (!_socket.IsCreated())
            return;

        // Для IPv6-сокета включаем режим Dual-Stack (IPV6_V6ONLY = 0), чтобы принимать и IPv6, и IPv4-пакеты.
        if (family == AF_INET6)
        {
            _socket.SetDualMode(true);
        }

        // Включаем SO_REUSEADDR, чтобы приложение могло быстро перепривязать порт после перезапуска.
        _socket.SetReuseAddress(true);

        // Если передан порт >= 0 (включая 0 для автовыбора эфемерного порта ОС), выполняем привязку.
        // Значение port < 0 оставляет сокет непривязанным (удобно для исходящего клиента).
        if (port >= 0)
        {
            // Пустой адрес означает прослушивание всех доступных интерфейсов (0.0.0.0 для IPv4, :: для IPv6).
            const bool bound = address.empty() ? _socket.Bind(port) : _socket.Bind(address, port);

            if (!bound)
            {
                // Сохраняем реальный код ошибки Bind до вызова Dispose(), чтобы закрытие не затёрло его.
                const int savedError = GET_NET_ERROR();
                // Освобождаем дескриптор, чтобы вызывающий код получил однозначное состояние IsCreated() == false.
                _socket.Dispose();
                // Восстанавливаем исходную причину сбоя (например EADDRINUSE / EACCES) для диагностики.
                SET_NET_ERROR(savedError);
                return;
            }
        }
    }

    UDPSocket::UDPSocket(Socket&& socket) noexcept : _socket(std::move(socket))
    {
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            СОСТОЯНИЕ, ПРИВЯЗКА И ЖИЗНЕННЫЙ ЦИКЛ                     ///
    ///////////////////////////////////////////////////////////////////////////

    Socket& UDPSocket::SockInternal() noexcept
    {
        // Возвращаем неконстантную ссылку на внутренний базовый сокет.
        return _socket;
    }

    const Socket& UDPSocket::SockInternal() const noexcept
    {
        // Возвращаем константную ссылку на внутренний базовый сокет.
        return _socket;
    }

    bool UDPSocket::IsCreated() const noexcept
    {
        // Делегируем проверку валидности дескриптора базовому классу Socket.
        return _socket.IsCreated();
    }

    bool UDPSocket::IsClosed() const noexcept
    {
        // Сокет считается закрытым, если внутренний дескриптор не открыт (INVALID_SOCKET).
        return _socket.IsClosed();
    }

    int UDPSocket::AddressFamily() const noexcept
    {
        // Возвращаем семейство адресов (AF_INET, AF_INET6 или 0 для закрытого сокета).
        return _socket.AddressFamily();
    }

    uint64_t UDPSocket::BytesSent() const noexcept
    {
        // Возвращаем накопительный счётчик успешно отправленных байтов из базового сокета.
        return _socket.BytesSent();
    }

    uint64_t UDPSocket::BytesRecv() const noexcept
    {
        // Возвращаем накопительный счётчик успешно принятых байтов из базового сокета.
        return _socket.BytesRecv();
    }

    bool UDPSocket::Bind(int port)
    {
        // Привязываем сокет к указанному порту на всех доступных локальных интерфейсах.
        return _socket.Bind(port);
    }

    bool UDPSocket::Bind(const std::string& address, int port)
    {
        // Если адрес не указан, используем короткую перегрузку Bind(port) для всех интерфейсов.
        if (address.empty())
            return _socket.Bind(port);

        // Иначе привязываемся к конкретному указанному адресу и порту.
        return _socket.Bind(address, port);
    }

    bool UDPSocket::Close() noexcept
    {
        // Закрываем системный дескриптор сокета (при уже закрытом сокете Socket::Close выставит SOCK_EBADF).
        return _socket.Close();
    }

    bool UDPSocket::Dispose() noexcept
    {
        // Закрываем сокет и сбрасываем все внутренние поля и счётчики базового объекта.
        return _socket.Dispose();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            РЕЖИМ 1: СОЕДИНЁННЫЙ UDP (CONNECTED MODE)                ///
    ///////////////////////////////////////////////////////////////////////////

    bool UDPSocket::Connect(const std::string& ip, int port)
    {
        // Делегируем псевдо-подключение базовому Socket: он проверяет порт, резолвит DNS,
        // обрабатывает Dual-Stack IPv4-mapped адреса и корректно выставляет коды ошибок.
        return _socket.Connect(ip, port);
    }

    int UDPSocket::Send(const char* data, int size, int flags)
    {
        // Делегируем отправку базовому Socket: он проверяет IsCreated(), data != nullptr, size > 0,
        // добавляет MSG_NOSIGNAL на Linux, обрабатывает EINTR и обновляет счётчик BytesSent().
        return _socket.Send(data, size, flags);
    }

    int UDPSocket::Send(const std::vector<uint8_t>& data, int flags)
    {
        // Проверяем, открыт ли сокет (чтобы пустой вектор на закрытом сокете не возвращал 0 вместо ошибки).
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return -1;
        }

        // Пустой вектор не требует системного вызова отправки.
        if (data.empty())
            return 0;

        // Защищаемся от переполнения int при приведении размера size_t.
        if (data.size() > static_cast<size_t>(std::numeric_limits<int>::max()))
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return -1;
        }

        // Отправляем сырой буфер вектора через основной метод Send.
        return _socket.Send(reinterpret_cast<const char*>(data.data()), static_cast<int>(data.size()), flags);
    }

    int UDPSocket::Send(const std::string& data, int flags)
    {
        // Проверяем, открыт ли сокет, до раннего выхода по пустой строке.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return -1;
        }

        // Пустую строку не отправляем.
        if (data.empty())
            return 0;

        // Проверяем, что длина строки помещается в int.
        if (data.size() > static_cast<size_t>(std::numeric_limits<int>::max()))
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return -1;
        }

        // Передаём байты строки в базовый метод Socket::Send.
        return _socket.Send(data.data(), static_cast<int>(data.size()), flags);
    }

    int UDPSocket::Recv(char* data, int size, int flags)
    {
        // Делегируем приём базовому Socket: он проверяет аргументы, повторяет вызов при EINTR
        // и автоматически увеличивает счётчик BytesRecv().
        return _socket.Recv(data, size, flags);
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            РЕЖИМ 2: СВОБОДНЫЙ UDP (DATAGRAM MODE)                   ///
    ///////////////////////////////////////////////////////////////////////////

    int UDPSocket::SendTo(const char* data, size_t size, const std::string& ip, int port, int flags)
    {
        // Защищаемся от переполнения int при приведении size_t -> int для системного API.
        if (size > static_cast<size_t>(std::numeric_limits<int>::max()))
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return -1;
        }

        // Делегируем отправку датаграммы базовому Socket::SendTo (он сам проверяет дескриптор,
        // диапазон порта, резолвит хост с поддержкой Dual-Stack, обрабатывает EINTR и обновляет BytesSent()).
        return _socket.SendTo(data, static_cast<int>(size), ip, port, flags);
    }

    int UDPSocket::SendTo(const std::vector<uint8_t>& data, const std::string& ip, int port, int flags)
    {
        // Передаём указатель на буфер вектора и его размер в основной метод SendTo.
        const char* ptr = data.empty() ? nullptr : reinterpret_cast<const char*>(data.data());
        return SendTo(ptr, data.size(), ip, port, flags);
    }

    int UDPSocket::SendTo(const std::string& data, const std::string& ip, int port, int flags)
    {
        // Передаём указатель на буфер строки и её длину в основной метод SendTo.
        const char* ptr = data.empty() ? nullptr : data.data();
        return SendTo(ptr, data.size(), ip, port, flags);
    }

    int UDPSocket::RecvFrom(char* data, size_t size, std::string& outIp, int& outPort, int flags)
    {
        // Сбрасываем выходные параметры до вызова, чтобы при любой ошибке они не содержали мусора.
        outIp.clear();
        outPort = 0;

        // Проверяем границы размера буфера (размер 0 или больше INT_MAX недопустим).
        if (size == 0 || size > static_cast<size_t>(std::numeric_limits<int>::max()))
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return -1;
        }

        // Делегируем приём датаграммы базовому Socket::RecvFrom: он безопасно извлекает IP и порт
        // без исключений std::stoi, повторяет вызов при EINTR и обновляет счётчик BytesRecv().
        return _socket.RecvFrom(data, static_cast<int>(size), outIp, outPort, flags);
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            ОЖИДАНИЕ СОБЫТИЙ И ДОСТУПНЫЕ ДАННЫЕ                      ///
    ///////////////////////////////////////////////////////////////////////////

    int UDPSocket::Available() const
    {
        // Возвращаем число байтов, ожидающих чтения в буфере ядра (FIONREAD).
        return _socket.Available();
    }

    bool UDPSocket::PollRead(long timeoutMs) const noexcept
    {
        // Опрашиваем сокет на готовность к чтению через poll / WSAPoll.
        return _socket.PollRead(timeoutMs);
    }

    bool UDPSocket::PollWrite(long timeoutMs) const noexcept
    {
        // Опрашиваем сокет на готовность к записи без блокировки через poll / WSAPoll.
        return _socket.PollWrite(timeoutMs);
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            ТАЙМАУТЫ, БУФЕРЫ И ОПЦИИ СОКЕТА                          ///
    ///////////////////////////////////////////////////////////////////////////

    int UDPSocket::SetSendTimeout(int timeoutMs) noexcept
    {
        // Настраиваем системный таймаут отправки SO_SNDTIMEO.
        return _socket.SetSendTimeout(timeoutMs);
    }

    int UDPSocket::SetRecvTimeout(int timeoutMs) noexcept
    {
        // Настраиваем системный таймаут приёма SO_RCVTIMEO.
        return _socket.SetRecvTimeout(timeoutMs);
    }

    int UDPSocket::GetSendTimeout() const noexcept
    {
        // Читаем текущий системный таймаут отправки в миллисекундах.
        return _socket.GetSendTimeout();
    }

    int UDPSocket::GetRecvTimeout() const noexcept
    {
        // Читаем текущий системный таймаут приёма в миллисекундах.
        return _socket.GetRecvTimeout();
    }

    int UDPSocket::SetSendBufferSize(int size) noexcept
    {
        // Задаём размер буфера отправки ядра SO_SNDBUF.
        return _socket.SetSendBufferSize(size);
    }

    int UDPSocket::SetRecvBufferSize(int size) noexcept
    {
        // Задаём размер буфера приёма ядра SO_RCVBUF.
        return _socket.SetRecvBufferSize(size);
    }

    int UDPSocket::GetSendBufferSize() const
    {
        // Читаем фактический размер буфера отправки ядра SO_SNDBUF.
        return _socket.GetSendBufferSize();
    }

    int UDPSocket::GetRecvBufferSize() const
    {
        // Читаем фактический размер буфера приёма ядра SO_RCVBUF.
        return _socket.GetRecvBufferSize();
    }

    bool UDPSocket::SetBlocking(bool blocking) noexcept
    {
        // Переключаем блокирующий / неблокирующий режим базового сокета.
        return _socket.SetBlocking(blocking);
    }

    bool UDPSocket::IsBlocking() const noexcept
    {
        // Возвращаем кэшированное состояние режима блокировки.
        return _socket.IsBlocking();
    }

    bool UDPSocket::SetReuseAddress(bool enable) noexcept
    {
        // Управляем системной опцией SO_REUSEADDR.
        return _socket.SetReuseAddress(enable);
    }

    bool UDPSocket::IsReuseAddress() const noexcept
    {
        // Читаем состояние опции SO_REUSEADDR.
        return _socket.IsReuseAddress();
    }

    bool UDPSocket::SetTtl(short ttl)
    {
        // Устанавливаем TTL (IPv4) или Hop Limit (IPv6) для обычных UDP-пакетов.
        return _socket.SetTtl(ttl);
    }

    short UDPSocket::GetTtl() const
    {
        // Читаем текущее значение TTL / Hop Limit.
        return _socket.GetTtl();
    }

    bool UDPSocket::SetBroadcast(bool enable) noexcept
    {
        // Включаем или отключаем разрешение широковещательной рассылки SO_BROADCAST.
        return _socket.SetBroadcast(enable);
    }

    bool UDPSocket::IsBroadcast() const noexcept
    {
        // Проверяем, включён ли SO_BROADCAST на сокете.
        return _socket.IsBroadcast();
    }

    bool UDPSocket::EnablePacketInfo(bool enable) noexcept
    {
        // Если сокет не создан или уже закрыт, выставляем SOCK_EBADF и завершаем с ошибкой.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return false;
        }

        // Преобразуем bool в целочисленный флаг (1 — включить, 0 — отключить).
        const int value = enable ? 1 : 0;

        if (_socket.AddressFamily() == AF_INET)
        {
            // Для IPv4 на обеих платформах используется стандартная опция IP_PKTINFO.
            return ::setsockopt(_socket.SockHandle(), IPPROTO_IP, IP_PKTINFO,
                                reinterpret_cast<const char*>(&value), sizeof(value)) != SOCKET_ERROR;
        }

        if (_socket.AddressFamily() == AF_INET6)
        {
            // На Windows опция называется IPV6_PKTINFO, а на Linux (RFC 3542) — IPV6_RECVPKTINFO.
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
            constexpr int optName = IPV6_PKTINFO;
#else
            constexpr int optName = IPV6_RECVPKTINFO;
#endif
            return ::setsockopt(_socket.SockHandle(), IPPROTO_IPV6, optName,
                                reinterpret_cast<const char*>(&value), sizeof(value)) != SOCKET_ERROR;
        }

        // Для неподдерживаемого семейства адресов явно фиксируем SOCK_EAFNOSUPPORT.
        SET_NET_ERROR(SOCK_EAFNOSUPPORT);
        return false;
    }

    bool UDPSocket::IsPacketInfoEnabled() const noexcept
    {
        // Если сокет закрыт, выставляем SOCK_EBADF и возвращаем false.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return false;
        }

        int       optval = 0;
        socklen_t optlen = sizeof(optval);
        int       result = SOCKET_ERROR;

        if (_socket.AddressFamily() == AF_INET)
        {
            // Читаем текущее состояние опции IP_PKTINFO для IPv4.
            result = ::getsockopt(_socket.SockHandle(), IPPROTO_IP, IP_PKTINFO,
                                  reinterpret_cast<char*>(&optval), &optlen);
        }
        else if (_socket.AddressFamily() == AF_INET6)
        {
            // Читаем состояние опции IPv6 PKTINFO с учётом различия констант Windows и Linux.
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
            constexpr int optName = IPV6_PKTINFO;
#else
            constexpr int optName = IPV6_RECVPKTINFO;
#endif
            result = ::getsockopt(_socket.SockHandle(), IPPROTO_IPV6, optName,
                                  reinterpret_cast<char*>(&optval), &optlen);
        }
        else
        {
            // Неподдерживаемое семейство адресов.
            SET_NET_ERROR(SOCK_EAFNOSUPPORT);
            return false;
        }

        // Если системный вызов завершился ошибкой, возвращаем false (код ошибки уже в GET_NET_ERROR()).
        if (result == SOCKET_ERROR)
            return false;

        // Ненулевое значение означает, что получение метаданных пакетов активно.
        return (optval != 0);
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            УПРАВЛЕНИЕ МУЛЬТИКАСТОМ (MULTICAST)                      ///
    ///////////////////////////////////////////////////////////////////////////

    bool UDPSocket::JoinMulticastGroup(const std::string& multicastIp, const std::string& localInterfaceIp) noexcept
    {
        // Если интерфейс не указан или передан "0.0.0.0", подписываемся на интерфейсе ОС по умолчанию.
        if (localInterfaceIp.empty() || localInterfaceIp == "0.0.0.0")
            return _socket.JoinMulticastGroup(multicastIp);

        // Иначе передаём конкретный интерфейс (IPv4-адрес или строковый индекс для IPv6) в Socket.
        return _socket.JoinMulticastGroup(multicastIp, localInterfaceIp);
    }

    bool UDPSocket::LeaveMulticastGroup(const std::string& multicastIp, const std::string& localInterfaceIp) noexcept
    {
        // Если интерфейс не указан или передан "0.0.0.0", отписываемся на интерфейсе ОС по умолчанию.
        if (localInterfaceIp.empty() || localInterfaceIp == "0.0.0.0")
            return _socket.LeaveMulticastGroup(multicastIp);

        // Иначе отписываемся от multicast-группы на указанном локальном интерфейсе.
        return _socket.LeaveMulticastGroup(multicastIp, localInterfaceIp);
    }

    bool UDPSocket::SetMulticastTTL(int ttl) noexcept
    {
        // Делегируем базовому Socket: он проверяет диапазон 0..255 и выбирает IP_MULTICAST_TTL / IPV6_MULTICAST_HOPS.
        return _socket.SetMulticastTtl(ttl);
    }

    int UDPSocket::GetMulticastTTL() const noexcept
    {
        // Читаем текущий TTL / Hop Limit для multicast-пакетов.
        return _socket.GetMulticastTtl();
    }

    bool UDPSocket::IsMulticastLoop() const
    {
        // Проверяем состояние опции Multicast Loopback.
        return _socket.IsMulticastLoopback();
    }

    bool UDPSocket::SetMulticastLoop(bool enable)
    {
        // Включаем или отключаем локальный эхо-возврат multicast-пакетов.
        return _socket.SetMulticastLoopback(enable);
    }

    bool UDPSocket::SetMulticastInterface(const std::string& interfaceId) noexcept
    {
        // Делегируем базовому Socket: он безопасно разбирает IPv4-адрес или индекс IPv6 без исключений.
        return _socket.SetMulticastInterface(interfaceId);
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            ЛОКАЛЬНЫЕ И УДАЛЁННЫЕ АДРЕСА                             ///
    ///////////////////////////////////////////////////////////////////////////

    std::string UDPSocket::LocalAddress(bool stripMappedPrefix) const
    {
        // Запрашиваем локальный IP-адрес без порта (includePort = false).
        std::string addr = _socket.LocalAddress(false);
        // При необходимости убираем префикс "::ffff:" у IPv4-mapped IPv6-адресов.
        if (stripMappedPrefix)
            return StripIPv4MappedPrefix(std::move(addr));

        return addr;
    }

    int UDPSocket::LocalPort() const
    {
        // Возвращаем локальный порт привязанного сокета.
        return _socket.LocalPort();
    }

    std::string UDPSocket::RemoteAddress(bool stripMappedPrefix) const
    {
        // Запрашиваем удалённый IP-адрес без порта (includePort = false).
        std::string addr = _socket.RemoteAddress(false);
        // При необходимости убираем префикс "::ffff:" у IPv4-mapped IPv6-адресов.
        if (stripMappedPrefix)
            return StripIPv4MappedPrefix(std::move(addr));

        return addr;
    }

    int UDPSocket::RemotePort() const
    {
        // Возвращаем удалённый порт, заданный через Connect().
        return _socket.RemotePort();
    }

    // Формирует подробный текстовый дамп состояния UDPSocket в виде строки.
    std::string UDPSocket::Dump() const
    {
        std::ostringstream stream;
        stream << "=== UDPSocket Dump ===\n";
        stream << _socket.Dump();
         return stream.str();
    }
}
