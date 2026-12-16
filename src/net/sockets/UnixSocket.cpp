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

#include "UnixSocket.h"
#include "private/PrivateNet.hpp"


#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
    // Заголовок Windows 10 (1803+) / Windows 11, определяющий структуру sockaddr_un и UNIX_PATH_MAX.
    #include <afunix.h>
#else
    // Стандартный заголовок POSIX для сокетов домена Unix (sockaddr_un).
    #include <sys/un.h>
#endif


namespace other::net::sockets
{
    namespace
    {
        /**
         * @brief Заполняет структуру `sockaddr_un` по файловому пути и вычисляет её точную длину.
         * @param [in]  path    Путь к файлу Unix-сокета (не пустой и не длиннее `MaxPathLength()`).
         * @param [out] addr    Заполняемая системная структура `sockaddr_un`.
         * @param [out] addrLen Точный размер структуры для передачи в `bind`/`connect`/`sendto`.
         * @return `true` при успехе; `false` при пустом (`SOCK_EINVAL`) или слишком длинном (`SOCK_ENAMETOOLONG`) пути.
         */
        bool BuildUnixAddress(const std::string& path, sockaddr_un& addr, socklen_t& addrLen) noexcept
        {
            // Пустой путь не может быть адресом файлового Unix-сокета.
            if (path.empty())
            {
                SET_NET_ERROR(SOCK_EINVAL);
                return false;
            }

            // Проверяем, что путь вместе с завершающим нулевым байтом поместится в sun_path.
            if (path.size() >= sizeof(addr.sun_path))
            {
                SET_NET_ERROR(SOCK_ENAMETOOLONG);
                return false;
            }

            // Обнуляем структуру целиком, чтобы гарантировать нулевой терминатор и отсутствие мусора.
            addr = {};
            addr.sun_family = AF_UNIX;
            std::memcpy(addr.sun_path, path.data(), path.size());

            // Вычисляем точную длину: смещение поля sun_path + длина строки + завершающий '\0'.
            addrLen = static_cast<socklen_t>(offsetof(sockaddr_un, sun_path) + path.size() + 1);
            return true;
        }

        /**
         * @brief Безопасно извлекает строковый путь из структуры `sockaddr_un` с учётом `addrLen`.
         * @param [in] addr    Системная структура адреса, заполненная ОС.
         * @param [in] addrLen Фактическая длина структуры, возвращённая ОС.
         * @return Строка пути либо пустая строка для безымянного сокета.
         */
        std::string ExtractUnixPath(const sockaddr_un& addr, socklen_t addrLen)
        {
            // Смещение начала поля sun_path внутри sockaddr_un.
            constexpr size_t pathOffset = offsetof(sockaddr_un, sun_path);

            // Если адрес не содержит ни одного байта пути (безымянный сокет), возвращаем пустую строку.
            if (addrLen <= static_cast<socklen_t>(pathOffset))
                return {};

            // Ограничиваем число проверяемых байтов и фактическим addrLen, и размером буфера sun_path.
            const size_t availBytes = std::min(static_cast<size_t>(addrLen) - pathOffset, sizeof(addr.sun_path));

            // Ищем первый нулевой терминатор в пределах availBytes (защита от нетерминированных буферов).
            const void* nulPos = std::memchr(addr.sun_path, '\0', availBytes);
            const size_t pathLen = (nulPos != nullptr)
                ? static_cast<size_t>(static_cast<const char*>(nulPos) - addr.sun_path)
                : availBytes;

            return std::string(addr.sun_path, pathLen);
        }
    } // anonymous namespace


    ///////////////////////////////////////////////////////////////////////////
    ///            ПРИВАТНЫЕ ВСПОМОГАТЕЛЬНЫЕ МЕТОДЫ                         ///
    ///////////////////////////////////////////////////////////////////////////

    void UnixSocket::CleanupBoundPath() noexcept
    {
        // Сохраняем текущий код ошибки потока, чтобы удаление файла сокета не перезаписало errno/WSAGetLastError().
        const int savedError = GET_NET_ERROR();

        // Если автоудаление включено и путь был привязан этим объектом, удаляем файл сокета с диска.
        if (_autoUnlink && !_boundPath.empty())
        {
            UnlinkPath(_boundPath);
        }

        // Очищаем сохранённый путь, чтобы не пытаться удалить его повторно.
        _boundPath.clear();

        // Восстанавливаем исходный код ошибки потока.
        SET_NET_ERROR(savedError);
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            КОНСТРУКТОРЫ, ФАБРИКИ, ПЕРЕМЕЩЕНИЕ И ДЕСТРУКТОР          ///
    ///////////////////////////////////////////////////////////////////////////
    UnixSocket::UnixSocket(int type, bool autoUnlink) noexcept
        : _socket(AF_UNIX, type, 0)
        , _autoUnlink(autoUnlink)
    {
        // Базовый Socket(AF_UNIX, type, 0) сам инициализирует Winsock2 (на Windows) и создаёт дескриптор.
        // При ошибке ОС (например SOCK_DGRAM на Windows -> WSAEPROTONOSUPPORT) код остаётся в GET_NET_ERROR().
    }

    UnixSocket::UnixSocket(Socket&& socket) noexcept
        : _socket(std::move(socket))
        , _autoUnlink(false)
    {
        // Готовый внешний или принятый через Accept() сокет не должен удалять серверный файл при закрытии.
    }

    UnixSocket::~UnixSocket() noexcept
    {
        // Сохраняем код ошибки потока, чтобы разрушение объекта не затирало errno/WSAGetLastError().
        const int savedError = GET_NET_ERROR();

        // Сначала закрываем дескриптор ОС, затем (если нужно) удаляем привязанный файл сокета.
        _socket.Dispose();
        CleanupBoundPath();

        // Восстанавливаем исходный код ошибки потока.
        SET_NET_ERROR(savedError);
    }

    UnixSocket::UnixSocket(UnixSocket&& other) noexcept
        : _socket(std::move(other._socket))
        , _boundPath(std::move(other._boundPath))
        , _autoUnlink(other._autoUnlink)
    {
        // Сбрасываем состояние исходного объекта, чтобы его деструктор не тронул перенесённый файл сокета.
        other._boundPath.clear();
        other._autoUnlink = false;
    }

    UnixSocket& UnixSocket::operator=(UnixSocket&& other) noexcept
    {
        // Защита от самоприсваивания (u = std::move(u)).
        if (this != &other)
        {
            // Закрываем текущий сокет и освобождаем его прежний файл сокета (если был привязан).
            _socket.Dispose();
            CleanupBoundPath();

            // Переносим дескриптор и метаданные из other.
            _socket     = std::move(other._socket);
            _boundPath  = std::move(other._boundPath);
            _autoUnlink = other._autoUnlink;

            // Обнуляем исходный объект.
            other._boundPath.clear();
            other._autoUnlink = false;
        }
        return *this;
    }

    UnixSocket UnixSocket::CreateServer(const std::string& path, int backlog, bool removeExisting, bool autoUnlink)
    {
        // Создаём потоковый Unix-сокет с нужной политикой автоудаления файла.
        UnixSocket server(SOCK_STREAM, autoUnlink);
        if (!server.IsCreated())
            return {};

        // Привязываем сервер к файловому пути и переводим его в режим прослушивания.
        if (!server.Bind(path, removeExisting) || !server.Listen(backlog))
        {
            // Сохраняем реальную причину сбоя до вызова Dispose().
            const int savedError = GET_NET_ERROR();
            server.Dispose();
            SET_NET_ERROR(savedError);
            return {};
        }

        return server;
    }

    UnixSocket UnixSocket::CreateClient(const std::string& path) noexcept
    {
        // Создаём потоковый Unix-сокет для клиента (автоудаление клиенту не нужно).
        UnixSocket client(SOCK_STREAM, false);
        if (!client.IsCreated())
            return {};

        // Подключаемся к серверу по указанному пути.
        if (!client.Connect(path))
        {
            // Сохраняем код ошибки Connect (например ENOENT / ECONNREFUSED) до закрытия сокета.
            const int savedError = GET_NET_ERROR();
            client.Dispose();
            SET_NET_ERROR(savedError);
            return {};
        }

        return client;
    }

    bool UnixSocket::CreatePair(UnixSocket& first, UnixSocket& second, int type) noexcept
    {
        // Отклоняем передачу одного и того же объекта в оба параметра (иначе второй дескриптор утечёт/затрёт первый).
        if (&first == &second)
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return false;
        }

        // Сбрасываем выходные объекты на случай, если в них уже лежали открытые сокеты.
        first.Dispose();
        second.Dispose();

#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        // В Windows Winsock2 системный вызов socketpair() отсутствует.
        LIBOTHER_UNUSED(type);
        SET_NET_ERROR(SOCK_EOPNOTSUPP);
        return false;
#else
        // На Linux создаём пару связанных безымянных Unix-сокетов в ядре без создания файлов на диске.
        int fds[2] = { -1, -1 };
        if (::socketpair(AF_UNIX, type, 0, fds) == SOCKET_ERROR)
            return false;

        // Передаём оба дескриптора под RAII-управление объектам Socket.
        Socket s1(fds[0]);
        Socket s2(fds[1]);
        if (!s1.IsCreated() || !s2.IsCreated())
        {
            const int savedError = GET_NET_ERROR();
            if (!s1.IsCreated()) CLOSE_SOCKET(fds[0]);
            if (!s2.IsCreated()) CLOSE_SOCKET(fds[1]);
            SET_NET_ERROR(savedError);
            return false;
        }

        first  = UnixSocket(std::move(s1));
        second = UnixSocket(std::move(s2));
        return true;
#endif
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            СОСТОЯНИЕ И УПРАВЛЕНИЕ ЖИЗНЕННЫМ ЦИКЛОМ                  ///
    ///////////////////////////////////////////////////////////////////////////

    Socket& UnixSocket::SockInternal() noexcept
    {
        // Возвращаем неконстантную ссылку на базовый Socket.
        return _socket;
    }

    const Socket& UnixSocket::SockInternal() const noexcept
    {
        // Возвращаем константную ссылку на базовый Socket.
        return _socket;
    }

    bool UnixSocket::IsCreated() const noexcept
    {
        // Проверяем, валиден ли системный дескриптор.
        return _socket.IsCreated();
    }

    bool UnixSocket::IsClosed() const noexcept
    {
        // Проверяем, закрыт ли сокет.
        return _socket.IsClosed();
    }

    int UnixSocket::SocketType() const noexcept
    {
        // Возвращаем тип сокета (SOCK_STREAM / SOCK_DGRAM / 0).
        return _socket.SockType();
    }

    uint64_t UnixSocket::BytesSent() const noexcept
    {
        // Возвращаем счётчик отправленных байтов из базового сокета.
        return _socket.BytesSent();
    }

    uint64_t UnixSocket::BytesRecv() const noexcept
    {
        // Возвращаем счётчик принятых байтов из базового сокета.
        return _socket.BytesRecv();
    }

    bool UnixSocket::Close() noexcept
    {
        // Закрываем системный дескриптор сокета.
        const bool closed = _socket.Close();
        // Сохраняем код ошибки Close() (например SOCK_EBADF при повторном закрытии) на время удаления файла.
        const int savedError = closed ? 0 : GET_NET_ERROR();
        // Удаляем привязанный файл сокета, если автоудаление включено.
        CleanupBoundPath();
        if (!closed)
            SET_NET_ERROR(savedError);
        return closed;
    }

    bool UnixSocket::Dispose() noexcept
    {
        // Полностью закрываем сокет и сбрасываем счётчики базового объекта.
        const bool disposed = _socket.Dispose();
        const int  savedError = disposed ? 0 : GET_NET_ERROR();
        // Удаляем привязанный файл сокета (если был) и очищаем путь.
        CleanupBoundPath();
        if (!disposed)
            SET_NET_ERROR(savedError);
        return disposed;
    }

    void UnixSocket::DoRecv()
    {
        // Запрещаем дальнейшее чтение (shutdown RD).
        _socket.DoRecv();
    }

    void UnixSocket::DoSend()
    {
        // Запрещаем дальнейшую запись и отправляем EOF (shutdown WR).
        _socket.DoSend();
    }

    void UnixSocket::DoBoth()
    {
        // Запрещаем и чтение, и запись (shutdown RDWR).
        _socket.DoBoth();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            ПРИВЯЗКА, ПРОСЛУШИВАНИЕ И ПОДКЛЮЧЕНИЕ                    ///
    ///////////////////////////////////////////////////////////////////////////

    bool UnixSocket::Bind(const std::string& path, bool removeExisting)
    {
        // Проверяем, что системный сокет создан и открыт.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return false;
        }

        // Формируем структуру sockaddr_un и проверяем длину пути.
        sockaddr_un addr    = {};
        socklen_t   addrLen = 0;
        if (!BuildUnixAddress(path, addr, addrLen))
            return false;

        // Если запрошено removeExisting, удаляем оставшийся от прошлого запуска файл сокета.
        if (removeExisting)
        {
            UnlinkPath(path);
        }

        // Заранее резервируем память под _boundPath ДО ::bind(), чтобы присваивание ниже не могло
        // выбросить std::bad_alloc после успешного создания файла сокета на диске.
        _boundPath.reserve(path.size());

        // Выполняем системную привязку ::bind() к файловому пути.
        if (::bind(_socket.SockHandle(), reinterpret_cast<const sockaddr*>(&addr), addrLen) == SOCKET_ERROR)
            return false;

        // Запоминаем привязанный путь для последующего автоудаления при закрытии (аллокация не требуется).
        _boundPath = path;
        return true;
    }

    bool UnixSocket::Listen(int backlog) noexcept
    {
        // Делегируем перевод сокета в режим прослушивания базовому Socket::Listen.
        return _socket.Listen(backlog);
    }

    UnixSocket UnixSocket::Accept() noexcept
    {
        // Извлекаем входящее клиентское подключение через базовый Socket::Accept.
        Socket clientSock = _socket.Accept();
        if (!clientSock.IsCreated())
            return {};

        // Оборачиваем клиентский сокет (autoUnlink автоматически выключен, чтобы не удалить файл сервера).
        return UnixSocket(std::move(clientSock));
    }

    bool UnixSocket::Connect(const std::string& path) noexcept
    {
        // Проверяем, что системный сокет открыт.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return false;
        }

        // Заполняем sockaddr_un и проверяем допустимость длины пути.
        sockaddr_un addr    = {};
        socklen_t   addrLen = 0;
        if (!BuildUnixAddress(path, addr, addrLen))
            return false;

        // Выполняем системный вызов подключения к Unix-сокету.
        if (::connect(_socket.SockHandle(), reinterpret_cast<const sockaddr*>(&addr), addrLen) != SOCKET_ERROR)
            return true;

        const int err = GET_NET_ERROR();
#if LIBOTHER_PLATFORM != LIBOTHER_PLATFORM_WINDOWS
        // На Linux при прерывании ::connect() сигналом EINTR подключение продолжается в ядре:
        // нельзя повторно вызывать ::connect() — ждём POLLOUT через PollSingle и проверяем SO_ERROR.
        if (err == SOCK_EINTR)
        {
            short revents = 0;
            const int pollRes = PollSingle(_socket.SockHandle(), POLLOUT, -1, revents);
            if (pollRes > 0)
            {
                const int sockErr = _socket.SockError();
                if (sockErr == 0 && (revents & (POLLERR | POLLHUP | POLLNVAL)) == 0)
                    return true;

                SET_NET_ERROR(sockErr > 0 ? sockErr : SOCK_ECONNREFUSED);
                return false;
            }
            return false;
        }
#endif
        SET_NET_ERROR(err);
        return false;
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            ПОТОКОВЫЙ ОБМЕН ДАННЫМИ (SOCK_STREAM)                    ///
    ///////////////////////////////////////////////////////////////////////////

    int UnixSocket::Send(const char* data, int size, int flags)
    {
        // Делегируем отправку базовому Socket (проверки аргументов, MSG_NOSIGNAL, EINTR, BytesSent).
        return _socket.Send(data, size, flags);
    }

    int UnixSocket::Send(const std::vector<uint8_t>& data, int flags)
    {
        // Проверяем, открыт ли сокет, до раннего выхода по пустому вектору.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return -1;
        }

        // Пустой вектор не требует системного вызова.
        if (data.empty())
            return 0;

        // Защищаемся от переполнения int при приведении size_t.
        if (data.size() > static_cast<size_t>(std::numeric_limits<int>::max()))
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return -1;
        }

        return _socket.Send(reinterpret_cast<const char*>(data.data()), static_cast<int>(data.size()), flags);
    }

    int UnixSocket::Send(const std::string& data, int flags)
    {
        // Проверяем, открыт ли сокет, до раннего выхода по пустой строке.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return -1;
        }

        if (data.empty())
            return 0;

        if (data.size() > static_cast<size_t>(std::numeric_limits<int>::max()))
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return -1;
        }

        return _socket.Send(data.data(), static_cast<int>(data.size()), flags);
    }

    bool UnixSocket::SendAll(const char* data, int size, int flags)
    {
        // Гарантированно отправляем весь буфер в цикле через Socket::SendAll.
        return _socket.SendAll(data, size, flags);
    }

    int UnixSocket::Recv(char* data, int size, int flags)
    {
        // Делегируем чтение базовому Socket (проверки аргументов, EINTR, BytesRecv).
        return _socket.Recv(data, size, flags);
    }

    bool UnixSocket::RecvAll(char* data, int size, int flags)
    {
        // Гарантированно вычитываем ровно size байтов через Socket::RecvAll.
        return _socket.RecvAll(data, size, flags);
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            ДАТАГРАММНЫЙ ОБМЕН (SOCK_DGRAM, LINUX)                   ///
    ///////////////////////////////////////////////////////////////////////////

    int UnixSocket::SendTo(const char* data, size_t size, const std::string& path, int flags) noexcept
    {
        // Проверяем, что сокет создан и открыт.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return -1;
        }

        // Проверяем корректность указателя и отсутствие переполнения int.
        if ((size > 0 && data == nullptr) || size > static_cast<size_t>(std::numeric_limits<int>::max()))
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return -1;
        }

        // Заполняем адрес получателя sockaddr_un.
        sockaddr_un addr    = {};
        socklen_t   addrLen = 0;
        if (!BuildUnixAddress(path, addr, addrLen))
            return -1;

        // Для пустого буфера завершаем без системного вызова (по аналогии с Socket::SendTo).
        if (size == 0)
            return 0;

        // На Linux подавляем сигнал SIGPIPE при отправке в закрытый сокет.
        int sendFlags = flags;
#if LIBOTHER_PLATFORM != LIBOTHER_PLATFORM_WINDOWS
        sendFlags |= MSG_NOSIGNAL;
#endif

        // Отправляем датаграмму, повторяя вызов при прерывании сигналом (EINTR).
        while (true)
        {
            const auto sent = ::sendto(_socket.SockHandle(),
                                       data,
                                       static_cast<int>(size),
                                       sendFlags,
                                       reinterpret_cast<const sockaddr*>(&addr),
                                       addrLen);
            if (sent != SOCKET_ERROR)
            {
                // Учитываем успешно отправленные байты в статистике базового сокета.
                if (sent > 0)
                    _socket.RecordBytesSent(static_cast<size_t>(sent));
                return static_cast<int>(sent);
            }

            if (GET_NET_ERROR() != SOCK_EINTR)
                return -1;
        }
    }

    int UnixSocket::SendTo(const std::string& data, const std::string& path, int flags) noexcept
    {
        // Передаём буфер строки и её длину в основной метод SendTo.
        const char* ptr = data.empty() ? nullptr : data.data();
        return SendTo(ptr, data.size(), path, flags);
    }

    int UnixSocket::RecvFrom(char* data, size_t size, std::string& outPath, int flags)
    {
        // Сбрасываем выходной путь до системного вызова, чтобы при ошибке не оставалось старых данных.
        outPath.clear();

        // Проверяем валидность сокета.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return -1;
        }

        // Проверяем буфер и его размер (от 1 до INT_MAX).
        if (data == nullptr || size == 0 || size > static_cast<size_t>(std::numeric_limits<int>::max()))
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return -1;
        }

        sockaddr_un senderAddr = {};
        socklen_t   senderLen  = sizeof(senderAddr);

        // Принимаем датаграмму, повторяя системный вызов при EINTR.
        while (true)
        {
            senderLen = sizeof(senderAddr);
            const auto recvd = ::recvfrom(_socket.SockHandle(),
                                          data,
                                          static_cast<int>(size),
                                          flags,
                                          reinterpret_cast<sockaddr*>(&senderAddr),
                                          &senderLen);
            if (recvd != SOCKET_ERROR)
            {
                // Учитываем принятые байты в статистике базового сокета (кроме MSG_PEEK).
                if (recvd > 0 && (flags & MSG_PEEK) == 0)
                    _socket.RecordBytesRecv(static_cast<size_t>(recvd));

                // Если отправитель привязан к файлу, извлекаем его строковый путь.
                outPath = ExtractUnixPath(senderAddr, senderLen);
                return static_cast<int>(recvd);
            }

            if (GET_NET_ERROR() != SOCK_EINTR)
                return -1;
        }
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            ОЖИДАНИЕ СОБЫТИЙ, ТАЙМАУТЫ И БУФЕРЫ                      ///
    ///////////////////////////////////////////////////////////////////////////

    int UnixSocket::Available() const
    {
        // Возвращаем число байтов, готовых к чтению в буфере ядра.
        return _socket.Available();
    }

    bool UnixSocket::PollRead(long timeoutMs) const noexcept
    {
        // Проверяем готовность сокета к чтению или Accept через poll / WSAPoll.
        return _socket.PollRead(timeoutMs);
    }

    bool UnixSocket::PollWrite(long timeoutMs) const noexcept
    {
        // Проверяем готовность сокета к записи без блокировки.
        return _socket.PollWrite(timeoutMs);
    }

    bool UnixSocket::SetBlocking(bool blocking) noexcept
    {
        // Переключаем блокирующий / неблокирующий режим.
        return _socket.SetBlocking(blocking);
    }

    bool UnixSocket::IsBlocking() const noexcept
    {
        // Возвращаем текущее состояние режима блокировки.
        return _socket.IsBlocking();
    }

    int UnixSocket::SetSendTimeout(int timeoutMs) noexcept
    {
        // Задаём системный таймаут отправки SO_SNDTIMEO.
        return _socket.SetSendTimeout(timeoutMs);
    }

    int UnixSocket::SetRecvTimeout(int timeoutMs) noexcept
    {
        // Задаём системный таймаут приёма SO_RCVTIMEO.
        return _socket.SetRecvTimeout(timeoutMs);
    }

    int UnixSocket::GetSendTimeout() const noexcept
    {
        // Читаем текущий таймаут отправки в миллисекундах.
        return _socket.GetSendTimeout();
    }

    int UnixSocket::GetRecvTimeout() const noexcept
    {
        // Читаем текущий таймаут приёма в миллисекундах.
        return _socket.GetRecvTimeout();
    }

    int UnixSocket::SetSendBufferSize(int size) noexcept
    {
        // Задаём размер системного буфера отправки SO_SNDBUF.
        return _socket.SetSendBufferSize(size);
    }

    int UnixSocket::SetRecvBufferSize(int size) noexcept
    {
        // Задаём размер системного буфера приёма SO_RCVBUF.
        return _socket.SetRecvBufferSize(size);
    }

    int UnixSocket::GetSendBufferSize() const
    {
        // Читаем фактический размер буфера отправки SO_SNDBUF.
        return _socket.GetSendBufferSize();
    }

    int UnixSocket::GetRecvBufferSize() const
    {
        // Читаем фактический размер буфера приёма SO_RCVBUF.
        return _socket.GetRecvBufferSize();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///            ПУТИ, ОЧИСТКА ФАЙЛА И УЧЁТНЫЕ ДАННЫЕ ПИРА                ///
    ///////////////////////////////////////////////////////////////////////////

    std::string UnixSocket::LocalPath() const
    {
        // Если сокет закрыт, выставляем SOCK_EBADF и возвращаем пустую строку.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return {};
        }

        // Запрашиваем локальный адрес сокета у ядра ОС.
        sockaddr_un addr    = {};
        socklen_t   addrLen = sizeof(addr);
        if (::getsockname(_socket.SockHandle(), reinterpret_cast<sockaddr*>(&addr), &addrLen) == SOCKET_ERROR)
            return {};

        // Безопасно извлекаем строковый путь из sun_path.
        return ExtractUnixPath(addr, addrLen);
    }

    std::string UnixSocket::PeerPath() const
    {
        // Если сокет закрыт, выставляем SOCK_EBADF и возвращаем пустую строку.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return {};
        }

        // Запрашиваем адрес удалённой стороны у ядра ОС.
        sockaddr_un addr    = {};
        socklen_t   addrLen = sizeof(addr);
        if (::getpeername(_socket.SockHandle(), reinterpret_cast<sockaddr*>(&addr), &addrLen) == SOCKET_ERROR)
            return {};

        // Безопасно извлекаем строковый путь пира.
        return ExtractUnixPath(addr, addrLen);
    }

    const std::string& UnixSocket::BoundPath() const noexcept
    {
        // Возвращаем путь, привязанный этим объектом (пустой, если объект сам не вызывал Bind()).
        return _boundPath;
    }

    void UnixSocket::SetAutoUnlink(bool enable) noexcept
    {
        // Управляем политикой автоматического удаления файла сокета при закрытии.
        _autoUnlink = enable;
    }

    bool UnixSocket::IsAutoUnlink() const noexcept
    {
        // Возвращаем текущее состояние флага автоудаления.
        return _autoUnlink;
    }

    bool UnixSocket::GetPeerCredentials(int& outPid, uint32_t& outUid, uint32_t& outGid) const noexcept
    {
        // Сбрасываем выходные параметры до проверки.
        outPid = 0;
        outUid = 0;
        outGid = 0;

        // Проверяем валидность сокета.
        if (!_socket.IsCreated())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return false;
        }

#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        // Опция SO_PEERCRED (ucred) специфична для Linux.
        SET_NET_ERROR(SOCK_EOPNOTSUPP);
        return false;
#else
        // Запрашиваем у ядра Linux структуру ucred (PID, UID, GID подключённого процесса).
        ucred     cred    = {};
        socklen_t credLen = sizeof(cred);
        if (::getsockopt(_socket.SockHandle(), SOL_SOCKET, SO_PEERCRED, &cred, &credLen) == SOCKET_ERROR)
            return false;

        outPid = static_cast<int>(cred.pid);
        outUid = static_cast<uint32_t>(cred.uid);
        outGid = static_cast<uint32_t>(cred.gid);
        return true;
#endif
    }

    size_t UnixSocket::MaxPathLength() noexcept
    {
        // Возвращаем максимальную длину пути в байтах без учёта завершающего нулевого символа.
        return sizeof(sockaddr_un::sun_path) - 1;
    }

    bool UnixSocket::UnlinkPath(const std::string& path) noexcept
    {
        // Пустой путь недопустим: фиксируем SOCK_EINVAL и возвращаем false.
        if (path.empty())
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return false;
        }

#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        // На Windows удаляем файл сокета через DeleteFileA и переносим код ошибки Win32 в GET_NET_ERROR().
        if (::DeleteFileA(path.c_str()) == 0)
        {
            SET_NET_ERROR(static_cast<int>(::GetLastError()));
            return false;
        }
        return true;
#else
        // На Linux ::unlink() удаляет файл сокета и напрямую устанавливает errno (GET_NET_ERROR()).
        return (::unlink(path.c_str()) == 0);
#endif
    }

    // Формирует подробный текстовый дамп состояния UnixSocket в виде строки.
    std::string UnixSocket::Dump() const
    {
        std::ostringstream stream;
        stream << "=== UnixSocket Dump ===\n";
        stream << "BoundPath  : " << (_boundPath.empty() ? "<none>" : _boundPath) << '\n';
        stream << "AutoUnlink : " << (_autoUnlink ? "true" : "false") << '\n';
        stream << _socket.Dump();
         return stream.str();
    }
}
