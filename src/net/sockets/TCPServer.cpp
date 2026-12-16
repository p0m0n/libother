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
 
#include "TCPServer.h"


namespace other::net::sockets
{
	
	// Возвращает количество непрочитанных/неотправленных байтов в `sendQueue`.
    size_t ClientEntry::QueuedBytes() const noexcept { return (sendOffset < sendQueue.size()) ? (sendQueue.size() - sendOffset) : 0; }
			
    
    // Создаёт неактивный сервер с заданной конфигурацией и настраивает размер батча в SocketSelector.
    TCPServer::TCPServer(const ServerConfig& config)
        : _socket()
        , _selector(0, config.maxEventsPerPoll)
        , _config(config)
        , _isListening(false)
        , _listenerRegistered(false)
        , _listenerPaused(false)
        , _stopRequested(false)
        , _wakeupSocket()
        , _wakeupWriteSocket()
        , _wakeupSignalHandle(INVALID_SOCKET)
        , _lastListenerResumeAttempt()
        , _nextClientId(0)
        , _stats()
    {
    }

    // Создаёт сервер и сразу запускает его на всех интерфейсах ("0.0.0.0" для IPv4 или "::" для IPv6).
    TCPServer::TCPServer(int family, int port, const ServerConfig& config) : TCPServer(config)
    {
        Start(port, (family == AF_INET6 ? "::" : "0.0.0.0"), _config.backlog, family);
    }

    // Создаёт сервер и сразу запускает его на конкретном интерфейсе (host) и порту.
    TCPServer::TCPServer(int family, const std::string& host, int port, const ServerConfig& config) : TCPServer(config)
    {
        Start(port, host, _config.backlog, family);
    }

    // Деструктор: гарантированно закрывает все клиентские соединения и слушающий сокет (RAII).
    TCPServer::~TCPServer() noexcept
    {
        try
        {
            Stop();
        }
        catch (...)
        {
            // Гасим исключение из пользовательского _onDisconnected, чтобы не вызвать std::terminate().
        }
    }

    // Конструктор перемещения: переносит все ресурсы и актуализирует указатели &_socket и &_wakeupSocket в _selector.
    TCPServer::TCPServer(TCPServer&& other) noexcept
        : _socket(std::move(other._socket))
        , _selector(std::move(other._selector))
        , _config(other._config)
        , _isListening(other._isListening)
        , _listenerRegistered(other._listenerRegistered)
        , _listenerPaused(other._listenerPaused)
        , _stopRequested(other._stopRequested.load(std::memory_order_acquire))
        , _wakeupSocket()
        , _wakeupWriteSocket()
        , _wakeupSignalHandle(INVALID_SOCKET)
        , _lastListenerResumeAttempt(other._lastListenerResumeAttempt)
        , _nextClientId(other._nextClientId)
        , _clients(std::move(other._clients))
        , _handleToClient(std::move(other._handleToClient))
        , _readBuffer(std::move(other._readBuffer))
        , _stats(other._stats)
        , _onConnected(std::move(other._onConnected))
        , _onData(std::move(other._onData))
        , _onDisconnected(std::move(other._onDisconnected))
        , _onError(std::move(other._onError))
    {
        {
            // Синхронизируем перенос сокетов пробуждения с возможным параллельным вызовом SignalWakeup() у источника.
            std::lock_guard<std::mutex> otherLock(other._wakeupMutex);
            _wakeupSocket      = std::move(other._wakeupSocket);
            _wakeupWriteSocket = std::move(other._wakeupWriteSocket);
            _wakeupSignalHandle.store(other._wakeupSignalHandle.exchange(INVALID_SOCKET, std::memory_order_acq_rel), std::memory_order_release);
        }

        // Сбрасываем буфер готовых событий от висячих указателей на поля other и обновляем адреса &_socket / &_wakeupSocket в _selector.
        _selector.ClearReadyEvents();
        if (_listenerRegistered && _socket.IsCreated())
            _selector.Modify(_socket, !_listenerPaused, false);
        if (_listenerRegistered && _wakeupSocket.IsCreated())
            _selector.Modify(_wakeupSocket, true, false);

        other._isListening               = false;
        other._listenerRegistered        = false;
        other._listenerPaused            = false;
        other._lastListenerResumeAttempt = std::chrono::steady_clock::time_point{};
        other._stopRequested.store(false, std::memory_order_release);
        other._nextClientId              = 0;
        other._stats                     = ServerStats{};
    }

    // Оператор перемещающего присваивания: сначала останавливает текущий сервер, затем забирает ресурсы other.
    TCPServer& TCPServer::operator=(TCPServer&& other) noexcept
    {
        if (this != &other)
        {
            try { Stop(); } catch (...) {}

            _socket             = std::move(other._socket);
            _selector           = std::move(other._selector);
            _config             = other._config;
            _isListening        = other._isListening;
            _listenerRegistered = other._listenerRegistered;
            _listenerPaused     = other._listenerPaused;
            _stopRequested.store(other._stopRequested.load(std::memory_order_acquire), std::memory_order_release);
            {
                // Синхронизируем перенос сокетов пробуждения под обоими мьютексами для защиты от гонки с SignalWakeup().
                std::scoped_lock lock(_wakeupMutex, other._wakeupMutex);
                _wakeupSocket      = std::move(other._wakeupSocket);
                _wakeupWriteSocket = std::move(other._wakeupWriteSocket);
                _wakeupSignalHandle.store(other._wakeupSignalHandle.exchange(INVALID_SOCKET, std::memory_order_acq_rel), std::memory_order_release);
            }

            _lastListenerResumeAttempt = other._lastListenerResumeAttempt;
            _nextClientId              = other._nextClientId;
            _clients                   = std::move(other._clients);
            _handleToClient            = std::move(other._handleToClient);
            _readBuffer                = std::move(other._readBuffer);
            _stats                     = other._stats;
            _onConnected               = std::move(other._onConnected);
            _onData                    = std::move(other._onData);
            _onDisconnected            = std::move(other._onDisconnected);
            _onError                   = std::move(other._onError);

            // Сбрасываем буфер готовых событий от висячих указателей на поля other и обновляем адреса &_socket / &_wakeupSocket в _selector.
            _selector.ClearReadyEvents();
            if (_listenerRegistered && _socket.IsCreated())
                _selector.Modify(_socket, !_listenerPaused, false);
            if (_listenerRegistered && _wakeupSocket.IsCreated())
                _selector.Modify(_wakeupSocket, true, false);

            other._isListening               = false;
            other._listenerRegistered        = false;
            other._listenerPaused            = false;
            other._lastListenerResumeAttempt = std::chrono::steady_clock::time_point{};
            other._stopRequested.store(false, std::memory_order_release);
            other._nextClientId              = 0;
            other._stats                     = ServerStats{};
        }
        return *this;
    }
	
	// Возвращает текущую конфигурацию сервера.
	const ServerConfig& TCPServer::Config() const noexcept { return _config; }
	
    // Обновляет конфигурацию сервера и размер батча событий в SocketSelector.
    void TCPServer::SetConfig(const ServerConfig& config)
    {
        _config = config;
        _selector.SetMaxEventsPerPoll(_config.maxEventsPerPoll);
    }

    // Заранее резервирует память в _selector и картах клиентов под capacity одновременных соединений.
    void TCPServer::Reserve(size_t capacity)
    {
        // Резервируем на 2 слота больше: под слушающий сокет _socket и дескриптор пробуждения _wakeupSocket.
        _selector.Reserve(capacity + 2U);
        _clients.reserve(capacity);
        _handleToClient.reserve(capacity);
    }
	
	// Устанавливает обработчик подключения нового клиента (вызывается в `PollOnce()` / `Run()`).
    void TCPServer::SetOnClientConnected(OnConnectedCallback callback) noexcept { _onConnected = std::move(callback); }
    // Устанавливает обработчик входящих данных от клиента (вызывается в `PollOnce()` / `Run()`).
    void TCPServer::SetOnClientData(OnDataCallback callback) noexcept { _onData = std::move(callback); }
    // Устанавливает обработчик отключения клиента (вызывается при разрыве, ошибке или `DisconnectClient()`).
    void TCPServer::SetOnClientDisconnected(OnDisconnectedCallback callback) noexcept { _onDisconnected = std::move(callback); }
    // Устанавливает обработчик системных ошибок сервера.
    void TCPServer::SetOnError(OnErrorCallback callback) noexcept { _onError = std::move(callback); }
	
    // Вызывает пользовательский колбэк ошибок, если он задан.
    void TCPServer::NotifyError(int errorCode, const std::string& context) const
    {
        if (_onError)
            _onError(errorCode, context);
    }

    // Инициализирует примитив пробуждения Event Loop для немедленного выхода из PollOnce(-1) / Run(-1).
    void TCPServer::InitWakeup() noexcept
    {
        std::lock_guard<std::mutex> lock(_wakeupMutex);
        if (_wakeupSocket.IsCreated())
            return;

        try
        {
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
            // На Windows создаём пару неблокирующих UDP-сокетов на loopback (127.0.0.1:0) для мгновенного пробуждения WSAPoll().
            Socket readSock(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (!readSock.IsCreated() || !readSock.SetBlocking(false))
                return;

            if (!readSock.Bind("127.0.0.1", 0))
                return;

            const int localPort = readSock.LocalPort();
            if (localPort <= 0)
                return;

            Socket writeSock(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (!writeSock.IsCreated() || !writeSock.SetBlocking(false))
                return;

            if (!writeSock.Connect("127.0.0.1", localPort))
                return;

            _wakeupSocket      = std::move(readSock);
            _wakeupWriteSocket = std::move(writeSock);
            _wakeupSignalHandle.store(_wakeupWriteSocket.SockHandle(), std::memory_order_release);
#else
            // На Linux создаём неблокирующую пару AF_UNIX SOCK_STREAM сокетов (настоящие сокеты для Socket() и epoll).
            int fds[2] = { -1, -1 };
            if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, fds) != 0)
                return;

            // Передаём владение читающим дескриптором в readSock; при сбое немедленно закрываем оба дескриптора без утечки.
            Socket readSock(fds[0]);
            if (!readSock.IsCreated())
            {
                ::close(fds[0]);
                ::close(fds[1]);
                return;
            }

            // Передаём владение пишущим дескриптором в writeSock; при сбое закрываем fds[1] (readSock сам закроет fds[0]).
            Socket writeSock(fds[1]);
            if (!writeSock.IsCreated())
            {
                ::close(fds[1]);
                return;
            }

            _wakeupSocket      = std::move(readSock);
            _wakeupWriteSocket = std::move(writeSock);
            _wakeupSignalHandle.store(_wakeupWriteSocket.SockHandle(), std::memory_order_release);
#endif
        }
        catch (...)
        {
            // Гасим возможный std::bad_alloc (например, из Bind/Connect на Windows), чтобы noexcept-метод не вызвал std::terminate().
        }
    }

    // Потокобезопасно отправляет сигнал пробуждения в Event Loop (вызывается из RequestStop()).
    void TCPServer::SignalWakeup() noexcept
    {
        std::lock_guard<std::mutex> lock(_wakeupMutex);
        const socket_t sigHandle = _wakeupSignalHandle.load(std::memory_order_acquire);
        if (sigHandle == INVALID_SOCKET)
            return;

        // Отправляем 1 байт в пишущий конец пары пробуждения — это мгновенно пробудит блокирующий Poll().
        const char byte = 1;
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        ::send(sigHandle, &byte, 1, 0);
#else
        const ssize_t ignored = ::send(sigHandle, &byte, 1, MSG_NOSIGNAL | MSG_DONTWAIT);
        (void)ignored;
#endif
    }

    // Вычитывает накопившиеся сигналы пробуждения из _wakeupSocket, сбрасывая готовность чтения.
    void TCPServer::DrainWakeup() noexcept
    {
        if (!_wakeupSocket.IsCreated())
            return;

        const socket_t handle = _wakeupSocket.SockHandle();
        char buf[64];
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        while (::recv(handle, buf, static_cast<int>(sizeof(buf)), 0) > 0)
        {
        }
#else
        while (true)
        {
            const ssize_t n = ::recv(handle, buf, sizeof(buf), MSG_DONTWAIT);
            if (n > 0)
                continue;
            if (n < 0 && errno == EINTR)
                continue;
            break;
        }
#endif
    }

    // Обнуляет потокобезопасный хэндл пробуждения и закрывает системные дескрипторы пробуждения.
    void TCPServer::CleanupWakeup() noexcept
    {
        std::lock_guard<std::mutex> lock(_wakeupMutex);
        _wakeupSignalHandle.store(INVALID_SOCKET, std::memory_order_release);
        if (_wakeupSocket.IsCreated())
            _wakeupSocket.Close();
        if (_wakeupWriteSocket.IsCreated())
            _wakeupWriteSocket.Close();
    }

    // Переводит слушающий сокет в неблокирующий режим и добавляет его (и _wakeupSocket) в _selector при первом PollOnce().
    bool TCPServer::EnsureListenerInSelector() noexcept
    {
        if (!_isListening || _socket.IsClosed())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return false;
        }

        if (_listenerRegistered)
            return true;

        // В Event Loop слушающий сокет должен быть неблокирующим, чтобы HandleAccept() не заблокировал поток.
        if (_socket.IsBlocking() && !_socket.SetBlocking(false))
            return false;

        // Гарантируем наличие дескриптора пробуждения до регистрации в селекторе.
        InitWakeup();

        try
        {
            if (!_selector.Add(_socket, !_listenerPaused, false))
                return false;

            if (_wakeupSocket.IsCreated())
                _selector.Add(_wakeupSocket, true, false);
        }
        catch (...)
        {
            _selector.Remove(_socket);
            SET_NET_ERROR(SOCK_ENOBUFS);
            return false;
        }

        _listenerRegistered = true;
        return true;
    }

    // Принимает накопившиеся входящие TCP-подключения в цикле до SOCK_EWOULDBLOCK (с лимитом за один тик).
    void TCPServer::HandleAccept()
    {
        // Ограничиваем число принимаемых подключений за один PollOnce() для защиты от голодания существующих клиентов при флуде.
        constexpr size_t kMaxAcceptsPerTick = 64U;
        size_t acceptedThisTick = 0;

        while (_isListening && _socket.IsCreated() && acceptedThisTick < kMaxAcceptsPerTick)
        {
            Socket clientSock = _socket.Accept();
            if (!clientSock.IsCreated())
            {
                const int err = GET_NET_ERROR();
				
                // Очередь входящих соединений полностью опустошена.
                if (err == SOCK_EWOULDBLOCK)
                    break;

                // При сигнале ОС или сброшенном в очереди подключении (ECONNABORTED) продолжаем принимать следующих клиентов.
                if (err == SOCK_EINTR || err == SOCK_ECONNABORTED)
                    continue;

                // При исчерпании лимита файловых дескрипторов временно приостанавливаем наблюдение за слушателем,
                // чтобы исключить 100% загрузку CPU в цикле PollOnce() до освобождения дескриптора.
                if (err == SOCK_EMFILE || err == SOCK_ENFILE)
                {
                    if (_listenerRegistered && !_listenerPaused && _socket.IsCreated())
                    {
                        if (_selector.Modify(_socket, false, false))
                        {
                            _listenerPaused            = true;
                            _lastListenerResumeAttempt = std::chrono::steady_clock::now();
                        }
                    }
                    NotifyError(err, "TCPServer::HandleAccept: file descriptor limit reached");
                    break;
                }

                NotifyError(err, "TCPServer::HandleAccept: accept failed");
                break;
            }

            ++acceptedThisTick;

            // Проверяем лимит одновременных подключений (защита от перегрузки).
            if (_config.maxClients > 0 && _clients.size() >= _config.maxClients)
            {
                ++_stats.totalRejected;
                clientSock.Close();
                NotifyError(SOCK_ENOBUFS, "TCPServer::HandleAccept: maxClients limit reached");
                continue;
            }

            // Переводим клиентский сокет в неблокирующий режим и применяем опции из ServerConfig.
            if (!clientSock.SetBlocking(false))
            {
                const int err = GET_NET_ERROR();
                ++_stats.totalRejected;
                clientSock.Close();
                NotifyError(err, "TCPServer::HandleAccept: failed to set non-blocking mode");
                continue;
            }

            if (_config.noDelay)
                clientSock.SetNoDelay(true);
			
            if (_config.keepAlive)
                clientSock.SetKeepAlive(true);

            const socket_t    clientHandle = clientSock.SockHandle();
            const std::string clientIp     = clientSock.RemoteAddress(false);
            const int         clientPort   = clientSock.RemotePort();
            const ClientId    newId        = ++_nextClientId;

            // Создаём запись клиента (время создания и счётчики байтов уже ведутся внутри clientSock).
            ClientEntry entry;
            entry.id     = newId;
            entry.socket = std::move(clientSock);
            entry.ip     = clientIp;
            entry.port   = clientPort;

            auto [it, inserted] = _clients.emplace(newId, std::move(entry));
            if (!inserted)
            {
                ++_stats.totalRejected;
                continue;
            }

            // Регистрируем дескриптор в _handleToClient и _selector с откатом при ошибке.
            try
            {
                _handleToClient.emplace(clientHandle, newId);
            }
            catch (...)
            {
                _clients.erase(it);
                throw;
            }

            // Оборачиваем _selector.Add() в try/catch, чтобы при std::bad_alloc не оставить зомби-клиента в картах.
            bool addedToSelector = false;
            try
            {
                addedToSelector = _selector.Add(it->second.socket, true, false);
            }
            catch (...)
            {
                _handleToClient.erase(clientHandle);
                _clients.erase(it);
                throw;
            }

            if (!addedToSelector)
            {
                const int err = GET_NET_ERROR();
                _handleToClient.erase(clientHandle);
                _clients.erase(it);
                ++_stats.totalRejected;
                NotifyError(err, "TCPServer::HandleAccept: SocketSelector::Add failed");
                continue;
            }

            ++_stats.totalAccepted;

            if (_onConnected)
                _onConnected(newId, clientIp, clientPort);
        }
    }

    // Вычитывает доступные данные от клиента в общий _readBuffer (с ограничением чанков за тик) и вызывает _onData.
    void TCPServer::HandleClientRead(ClientId id)
    {
        // Ограничиваем размер чанка пределом INT_MAX, чтобы избежать переполнения при приведении к int в Socket::Recv().
        constexpr size_t kMaxInt      = static_cast<size_t>(std::numeric_limits<int>::max());
        const size_t     rawChunkSize = (_config.readChunkSize > 0) ? _config.readChunkSize : 4096U;
        const size_t     chunkSize    = (rawChunkSize > kMaxInt) ? kMaxInt : rawChunkSize;

        if (_readBuffer.size() < chunkSize)
            _readBuffer.resize(chunkSize);

        // Ограничиваем число порций чтения на одного клиента за один PollOnce() для защиты от голодания других клиентов.
        constexpr size_t kMaxChunksPerTick = 16U;
        size_t chunksRead = 0;

        while (chunksRead < kMaxChunksPerTick)
        {
            // Проверяем наличие клиента на каждой итерации: колбэк _onData мог закрыть это соединение или остановить сервер.
            if (!_isListening)
                return;

            auto it = _clients.find(id);
            if (it == _clients.end())
                return;

            ClientEntry& entry = it->second;
            int n = entry.socket.Recv(reinterpret_cast<char*>(_readBuffer.data()), static_cast<int>(chunkSize));
            if (n > 0)
            {
                ++chunksRead;
                _stats.totalBytesReceived += static_cast<uint64_t>(n);

                if (_onData)
                    _onData(id, _readBuffer.data(), static_cast<size_t>(n));

                // Если вернулось меньше полного чанка, в буфере ядра больше ничего нет — избегаем лишнего Recv().
                if (static_cast<size_t>(n) < chunkSize)
                    break;
            }
            else if (n == 0)
            {
                // Штатное закрытие соединения удалённой стороной (EOF).
                CloseClientInternal(id, 0);
                return;
            }
            else
            {
                const int err = GET_NET_ERROR();
                if (err == SOCK_EWOULDBLOCK)
                    break;
                if (err == SOCK_EINTR)
                    continue;

                CloseClientInternal(id, err);
                return;
            }
        }
    }

    // Досылает отложенные байты из sendQueue при готовности сокета к записи.
    void TCPServer::HandleClientWrite(ClientId id) noexcept
    {
        auto it = _clients.find(id);
        if (it == _clients.end())
            return;

        ClientEntry& entry = it->second;

        while (entry.QueuedBytes() > 0)
        {
            const size_t remaining = entry.QueuedBytes();
            const int    toSend    = (remaining > static_cast<size_t>(std::numeric_limits<int>::max())) ? std::numeric_limits<int>::max() : static_cast<int>(remaining);

            int sent = entry.socket.Send(reinterpret_cast<const char*>(entry.sendQueue.data() + entry.sendOffset), toSend);
            if (sent > 0)
            {
                entry.sendOffset      += static_cast<size_t>(sent);
                _stats.totalBytesSent += static_cast<uint64_t>(sent);
            }
            else if (sent == 0)
            {
                // Буфер отправки ОС заполнен — дождёмся следующего события Write.
                break;
            }
            else
            {
                const int err = GET_NET_ERROR();
                if (err == SOCK_EINTR)
                    continue;

                try 
				{ 
				    CloseClientInternal(id, err); 
				} 
				catch (...) 
				{
				}
				
                return;
            }
        }

        // Если очередь полностью отправлена — очищаем буфер и при необходимости отключаем watchWrite или закрываем сокет.
        if (entry.QueuedBytes() == 0)
        {
            entry.sendQueue.clear();
            entry.sendOffset = 0;

            // Освобождаем избыточную зарезервированную память очереди после крупных всплесков отправки (> 64 КБ).
            if (entry.sendQueue.capacity() > 65536U)
                std::vector<uint8_t>().swap(entry.sendQueue);

            if (entry.pendingClose)
            {
                try
                {
                    CloseClientInternal(id, 0);
                }
                catch (...)
                {
                }

                return;
            }

            if (entry.watchingWrite)
            {
                if (_selector.Modify(entry.socket, true, false))
                {
                    entry.watchingWrite = false;
                }
                else
                {
                    // Не удалось отключить watchWrite в селекторе — закрываем клиента, чтобы избежать бесконечных пробуждений.
                    const int modErr = GET_NET_ERROR();
                    try
                    {
                        CloseClientInternal(id, modErr);
                    }
                    catch (...)
                    {
                    }
                    return;
                }
            }
        }
    }

    // Удаляет клиента из селектора и карт, закрывает сокет и уведомляет _onDisconnected.
    void TCPServer::CloseClientInternal(ClientId id, int errorCode)
    {
        auto it = _clients.find(id);
        if (it == _clients.end())
            return;

        const socket_t handle = it->second.socket.SockHandle();

        // Снимаем наблюдение до закрытия сокета, чтобы дескриптор не успел переиспользоваться ядром.
        _selector.Remove(handle);
        _handleToClient.erase(handle);
        it->second.socket.Close();
        _clients.erase(it);

        // Освободился файловый дескриптор: если приём новых подключений был приостановлен из-за EMFILE/ENFILE — возобновляем его.
        if (_listenerPaused && _isListening && _listenerRegistered && _socket.IsCreated())
        {
            if (_selector.Modify(_socket, true, false))
                _listenerPaused = false;
        }

        ++_stats.totalDisconnected;

        if (_onDisconnected)
            _onDisconnected(id, errorCode);
    }

    // Запускает прослушивание на уже созданном и привязанном сокете с размером очереди из _config.
    bool TCPServer::Start() noexcept
    {
        return Start(_config.backlog > 0 ? _config.backlog : SOMAXCONN);
    }

    // Запускает прослушивание на уже созданном и привязанном сокете с заданным backlog.
    bool TCPServer::Start(int backlog) noexcept
    {
        if (!_socket.IsCreated() || _isListening)
        {
            SET_NET_ERROR(_isListening ? SOCK_EISCONN : SOCK_EBADF);
            return false;
        }

        const int effectiveBacklog = (backlog > 0) ? backlog : SOMAXCONN;
        if (!_socket.Listen(effectiveBacklog))
            return false;

        _isListening        = true;
        _listenerRegistered = false;
        _listenerPaused     = false;
        _stopRequested.store(false, std::memory_order_release);
        // Заранее создаём дескриптор пробуждения, чтобы RequestStop() сработал даже до первого PollOnce().
        InitWakeup();
        _stats.startedAt    = other::time::DateTime::Now();
        return true;
    }

    // Универсальный запуск: создаёт сокет, настраивает опции из _config, выполняет Bind и Listen.
    bool TCPServer::Start(int port, const std::string& address, int backlog, int family)
    {
        if (_isListening || _socket.IsCreated())
            Stop();

        // Если семейство не задано явно (-1), определяем IPv6 по наличию ':' в адресе.
        if (family == -1)
            family = (address.find(':') != std::string::npos) ? AF_INET6 : AF_INET;

        _socket = Socket(family, SOCK_STREAM, IPPROTO_TCP);
        if (!_socket.IsCreated())
        {
            const int err = GET_NET_ERROR();
            NotifyError(err, "TCPServer::Start: socket creation failed");
            SET_NET_ERROR(err);
            return false;
        }

        if (family == AF_INET6)
            _socket.SetDualMode(_config.dualStack);

#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        // На Windows опции SO_EXCLUSIVEADDRUSE и SO_REUSEADDR взаимоисключающие: при exclusiveAddressUse не ставим reuseAddress.
        if (_config.exclusiveAddressUse)
        {
            if (!_socket.SetExclusiveAddressUse(true))
            {
                const int err = GET_NET_ERROR();
                _socket.Close();
                NotifyError(err, "TCPServer::Start: SetExclusiveAddressUse failed");
                SET_NET_ERROR(err);
                return false;
            }
        }
        else if (_config.reuseAddress)
        {
            _socket.SetReuseAddress(true);
        }
#else
        if (_config.reuseAddress)
            _socket.SetReuseAddress(true);
#endif

        if (!_socket.Bind(address, port))
        {
            const int err = GET_NET_ERROR();
            _socket.Close();
            NotifyError(err, "TCPServer::Start: bind failed");
            SET_NET_ERROR(err);
            return false;
        }

        const int effectiveBacklog = (backlog > 0) ? backlog : (_config.backlog > 0 ? _config.backlog : SOMAXCONN);
        if (!_socket.Listen(effectiveBacklog))
        {
            const int err = GET_NET_ERROR();
            _socket.Close();
            NotifyError(err, "TCPServer::Start: listen failed");
            SET_NET_ERROR(err);
            return false;
        }

        _isListening               = true;
        _listenerRegistered        = false;
        _listenerPaused            = false;
        _lastListenerResumeAttempt = std::chrono::steady_clock::time_point{};
        _stopRequested.store(false, std::memory_order_release);
        // Заранее создаём дескриптор пробуждения, чтобы RequestStop() сработал даже до первого PollOnce().
        InitWakeup();
        _stats              = ServerStats{};
        _stats.startedAt    = other::time::DateTime::Now();
        return true;
    }

    // Останавливает сервер: сбрасывает состояние и освобождает ресурсы до вызова пользовательских колбэков _onDisconnected.
    bool TCPServer::Stop()
    {
        _stopRequested.store(true, std::memory_order_release);
        SignalWakeup();

        // Помечаем сервер остановленным и освобождаем селектор, пробуждение и слушающий сокет до вызова колбэков.
        _isListening               = false;
        _selector.Clear();
        _listenerRegistered        = false;
        _listenerPaused            = false;
        _lastListenerResumeAttempt = std::chrono::steady_clock::time_point{};

        // Освобождаем сокеты пробуждения после очистки _selector.
        CleanupWakeup();

        bool success = true;
        if (_socket.IsCreated())
            success = _socket.Close();

        // Переносим таблицу клиентов в локальный контейнер, чтобы закрыть все сокеты даже при исключении в _onDisconnected.
        auto clientsToClose = std::move(_clients);
        _clients.clear();
        _handleToClient.clear();

        // Сначала закрываем все клиентские сокеты и обновляем статистику, исключая утечку дескрипторов.
        for (auto& [cid, entry] : clientsToClose)
        {
            (void)cid;
            entry.socket.Close();
        }
        _stats.totalDisconnected += static_cast<uint64_t>(clientsToClose.size());

        // Уведомляем _onDisconnected по каждому клиенту; при исключении сохраняем первое и пробрасываем после цикла.
        std::exception_ptr firstException;
        if (_onDisconnected)
        {
            for (const auto& [cid, entry] : clientsToClose)
            {
                (void)entry;
                try
                {
                    _onDisconnected(cid, 0);
                }
                catch (...)
                {
                    if (!firstException)
                        firstException = std::current_exception();
                }
            }
        }

        if (firstException)
            std::rethrow_exception(firstException);

        return success;
    }

    // Потокобезопасно запрашивает выход из блокирующего цикла Run() и немедленно пробуждает Poll().
    void TCPServer::RequestStop() noexcept
    {
        _stopRequested.store(true, std::memory_order_release);
        SignalWakeup();
    }

    // Выполняет одну итерацию событийного цикла сервера через SocketSelector.
    int TCPServer::PollOnce(int timeoutMs)
    {
        if (!EnsureListenerInSelector())
            return -1;

        // Если слушатель был приостановлен из-за EMFILE/ENFILE, периодически пытаемся возобновить его
        // (или сразу при отсутствии клиентов), чтобы сервер не остался глухим после освобождения внешних дескрипторов.
        if (_listenerPaused && _isListening && _listenerRegistered && _socket.IsCreated())
        {
            const auto now = std::chrono::steady_clock::now();
            if (_clients.empty() || (now - _lastListenerResumeAttempt) >= std::chrono::milliseconds(100))
            {
                _lastListenerResumeAttempt = now;
                if (_selector.Modify(_socket, true, false))
                    _listenerPaused = false;
            }
        }

        int ready = _selector.Poll(timeoutMs);
        if (ready <= 0)
        {
            if (ready < 0)
            {
                // Сохраняем и восстанавливаем код системной ошибки вокруг NotifyError(), чтобы Run() увидел исходный код.
                const int pollErr = GET_NET_ERROR();
                NotifyError(pollErr, "TCPServer::PollOnce: SocketSelector::Poll failed");
                SET_NET_ERROR(pollErr);
            }

            return ready;
        }

        // Копируем готовые события в локальный вектор для защиты от реентерабельного Stop()/PollOnce() внутри колбэков.
        const std::vector<SelectorEvent> readyEvents = _selector.ReadyEvents();
        const socket_t listenHandle = _socket.SockHandle();
        const socket_t wakeupHandle = _wakeupSocket.SockHandle();
        int processed = ready;

        // Обходим только сработавшие события за O(K); удаление клиентов и вызов Stop() внутри колбэков безопасны.
        for (const auto& ev : readyEvents)
        {
            // Если один из предыдущих колбэков остановил сервер — немедленно прерываем обработку оставшихся событий.
            if (!_isListening)
                break;

            // Внутренний сигнал пробуждения из RequestStop() дренируем и не передаём в обработку клиентов.
            if (wakeupHandle != INVALID_SOCKET && ev.handle == wakeupHandle)
            {
                DrainWakeup();
                if (processed > 0)
                    --processed;
                continue;
            }

            if (ev.handle == listenHandle && ev.socket == &_socket)
            {
                if (ev.IsReadable())
                    HandleAccept();
                else if (ev.HasCriticalError())
                    NotifyError(_socket.SockError(), "TCPServer::PollOnce: listener socket error");
                continue;
            }

            auto mapIt = _handleToClient.find(ev.handle);
            if (mapIt == _handleToClient.end())
                continue;

            const ClientId clientId = mapIt->second;

            // Защита от гонки переиспользования fd: убеждаемся, что событие относится именно к текущему объекту Socket клиента.
            auto clientIt = _clients.find(clientId);
            if (clientIt == _clients.end() || ev.socket != &clientIt->second.socket)
                continue;

            // Сначала вычитываем доступные данные, чтобы не потерять хвост перед закрытием.
            if (ev.IsReadable())
                HandleClientRead(clientId);

            if (!_isListening)
                break;

            clientIt = _clients.find(clientId);
            if (clientIt == _clients.end())
                continue;

            if (ev.HasCriticalError())
            {
                const int sockErr = clientIt->second.socket.SockError();
                CloseClientInternal(clientId, sockErr > 0 ? sockErr : SOCK_ECONNRESET);
                continue;
            }

            if (ev.IsWritable())
                HandleClientWrite(clientId);
        }

        return processed;
    }

    // Запускает непрерывный цикл обработки событий до RequestStop() или Stop().
    bool TCPServer::Run(int pollTimeoutMs)
    {
        if (!_isListening || _socket.IsClosed())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return false;
        }

        // Не сбрасываем _stopRequested здесь: флаг сбрасывается только в Start(), чтобы RequestStop() до входа в Run() не потерялся.
        while (!_stopRequested.load(std::memory_order_acquire) && _isListening)
        {
            int res = PollOnce(pollTimeoutMs);
            if (res < 0 && GET_NET_ERROR() != SOCK_EINTR)
                return false;
        }

        return true;
    }

    // Проверяет наличие ожидающих подключений через Socket::PollRead().
    bool TCPServer::Pending(int timeoutMs) const noexcept
    {
        if (!_isListening || _socket.IsClosed())
            return false;
		
        return _socket.PollRead(timeoutMs);
    }

    // Принимает входящего клиента как сырой Socket с применением опций из _config.
    Socket TCPServer::AcceptSocket() noexcept
    {
        if (!_isListening || _socket.IsClosed())
        {
            SET_NET_ERROR(SOCK_EBADF);
            return Socket();
        }

        Socket clientSock = _socket.Accept();
        if (clientSock.IsCreated())
        {
            if (_config.noDelay)
                clientSock.SetNoDelay(true);
			
            if (_config.keepAlive)
                clientSock.SetKeepAlive(true);
			
            ++_stats.totalAccepted;
        }
		
        return clientSock;
    }

    // Принимает входящего клиента и возвращает его IP и порт.
    Socket TCPServer::Accept(std::string& outClientIp, int& outClientPort)
    {
        Socket clientSocket = AcceptSocket();
        if (!clientSocket.IsCreated())
        {
            outClientIp.clear();
            outClientPort = 0;
            return Socket();
        }

        outClientIp   = clientSocket.RemoteAddress(false);
        outClientPort = clientSocket.RemotePort();
        return clientSocket;
    }

    // Принимает входящего клиента и оборачивает его в потоковый SocketStream.
    SocketStream TCPServer::AcceptStream() noexcept
    {
        return SocketStream(AcceptSocket());
    }

    // Неблокирующе отправляет сырые байты клиенту; остаток помещает в sendQueue.
    bool TCPServer::Send(ClientId id, const char* data, size_t size)
    {
        if (data == nullptr || size == 0)
        {
            SET_NET_ERROR(SOCK_EINVAL);
            return false;
        }

        auto it = _clients.find(id);
        if (it == _clients.end())
        {
            SET_NET_ERROR(SOCK_ENOENT);
            return false;
        }

        ClientEntry& entry = it->second;
        if (entry.pendingClose)
        {
            SET_NET_ERROR(SOCK_ENOTCONN);
            return false;
        }

        const size_t queued = entry.QueuedBytes();
        if (_config.maxClientSendQueue > 0 && (size > _config.maxClientSendQueue || queued > _config.maxClientSendQueue - size))
        {
            SET_NET_ERROR(SOCK_ENOBUFS);
            return false;
        }

        size_t offset = 0;

        // Если очередь пуста — пробуем отправить данные напрямую без буферизации.
        if (queued == 0)
        {
            while (offset < size)
            {
                const size_t rem    = size - offset;
                const int    toSend = (rem > static_cast<size_t>(std::numeric_limits<int>::max())) ? std::numeric_limits<int>::max() : static_cast<int>(rem);

                int sent = entry.socket.Send(data + offset, toSend);
                if (sent > 0)
                {
                    offset                += static_cast<size_t>(sent);
                    _stats.totalBytesSent += static_cast<uint64_t>(sent);
                }
                else if (sent == 0)
                {
                    // Буфер отправки ядра заполнен — остаток уйдёт в sendQueue.
                    break;
                }
                else
                {
                    const int err = GET_NET_ERROR();
                    if (err == SOCK_EINTR)
                        continue;

                    CloseClientInternal(id, err);
                    SET_NET_ERROR(err);
                    return false;
                }
            }
        }

        // Остаток складываем в sendQueue и включаем наблюдение за Write в _selector.
        if (offset < size)
        {
            if (entry.sendOffset > 0 && entry.sendOffset >= entry.sendQueue.size() / 2U)
            {
                entry.sendQueue.erase(entry.sendQueue.begin(), entry.sendQueue.begin() + static_cast<std::ptrdiff_t>(entry.sendOffset));
                entry.sendOffset = 0;
            }

            const auto* begin = reinterpret_cast<const uint8_t*>(data + offset);
            entry.sendQueue.insert(entry.sendQueue.end(), begin, begin + (size - offset));

            if (!entry.watchingWrite)
            {
                if (_selector.Modify(entry.socket, true, true))
                {
                    entry.watchingWrite = true;
                }
                else
                {
                    // Не удалось включить watchWrite в селекторе — отложенный буфер никогда не отправится, закрываем клиента.
                    const int modErr = GET_NET_ERROR();
                    CloseClientInternal(id, modErr);
                    SET_NET_ERROR(modErr);
                    return false;
                }
            }
        }

        return true;
    }

    // Неблокирующе отправляет строку std::string клиенту.
    bool TCPServer::Send(ClientId id, const std::string& data)
    {
        if (data.empty())
            return HasClient(id);
		
        return Send(id, data.data(), data.size());
    }

    // Неблокирующе отправляет сырые байты ByteBuffer клиенту.
    bool TCPServer::Send(ClientId id, const ByteBuffer& buffer)
    {
        if (buffer.Empty())
            return HasClient(id);
		
        return Send(id, reinterpret_cast<const char*>(buffer.Data()), buffer.Size());
    }

    // Отправляет ByteBuffer с 4-байтным заголовком длины в Big-Endian атомарно (совместим с SocketStream::ReadPacket).
    bool TCPServer::SendPacket(ClientId id, const ByteBuffer& packet)
    {
        if (packet.Size() > static_cast<size_t>(std::numeric_limits<int>::max()))
        {
            SET_NET_ERROR(SOCK_EMSGSIZE);
            return false;
        }

        auto it = _clients.find(id);
        if (it == _clients.end())
        {
            SET_NET_ERROR(SOCK_ENOENT);
            return false;
        }

        ClientEntry& entry = it->second;
        if (entry.pendingClose)
        {
            SET_NET_ERROR(SOCK_ENOTCONN);
            return false;
        }

        const size_t totalSize = sizeof(uint32_t) + packet.Size();
        if (_config.maxClientSendQueue > 0 && (totalSize > _config.maxClientSendQueue || entry.QueuedBytes() > _config.maxClientSendQueue - totalSize))
        {
            SET_NET_ERROR(SOCK_ENOBUFS);
            return false;
        }

        // Собираем 4-байтный Big-Endian заголовок и полезную нагрузку в единый буфер до начала отправки,
        // чтобы при std::bad_alloc не возникло рассинхронизации фрейминга (заголовок без тела).
        const uint32_t netSize = htonl(static_cast<uint32_t>(packet.Size()));
        std::vector<uint8_t> framed;
        framed.reserve(totalSize);
        const auto* headerBytes = reinterpret_cast<const uint8_t*>(&netSize);
        framed.insert(framed.end(), headerBytes, headerBytes + sizeof(netSize));
        if (!packet.Empty())
            framed.insert(framed.end(), packet.Data(), packet.Data() + packet.Size());

        // Заранее резервируем место в sendQueue, чтобы буферизация остатка внутри Send() не могла бросить std::bad_alloc.
        if (entry.sendOffset > 0 && entry.sendOffset >= entry.sendQueue.size() / 2U)
        {
            entry.sendQueue.erase(entry.sendQueue.begin(), entry.sendQueue.begin() + static_cast<std::ptrdiff_t>(entry.sendOffset));
            entry.sendOffset = 0;
        }
        entry.sendQueue.reserve(entry.sendQueue.size() + totalSize);

        return Send(id, reinterpret_cast<const char*>(framed.data()), framed.size());
    }

    // Рассылает сырые байты всем подключённым клиентам (кроме excludeClientId).
    size_t TCPServer::Broadcast(const char* data, size_t size, ClientId excludeClientId)
    {
        if (data == nullptr || size == 0 || _clients.empty())
            return 0;

        // Копируем список ID заранее, чтобы избежать инвалидации итераторов при закрытии клиента по ошибке.
        std::vector<ClientId> ids = GetClientIds();
        size_t sentCount = 0;

        for (ClientId cid : ids)
        {
            if (cid == excludeClientId)
                continue;
			
            if (Send(cid, data, size))
                ++sentCount;
        }

        return sentCount;
    }

    // Рассылает строку всем подключённым клиентам.
    size_t TCPServer::Broadcast(const std::string& data, ClientId excludeClientId)
    {
        if (data.empty())
            return 0;
		
        return Broadcast(data.data(), data.size(), excludeClientId);
    }

    // Рассылает пакет ByteBuffer всем подключённым клиентам.
    size_t TCPServer::BroadcastPacket(const ByteBuffer& packet, ClientId excludeClientId)
    {
        if (_clients.empty())
            return 0;

        std::vector<ClientId> ids = GetClientIds();
        size_t sentCount = 0;

        for (ClientId cid : ids)
        {
            if (cid == excludeClientId)
                continue;
			
            if (SendPacket(cid, packet))
                ++sentCount;
        }

        return sentCount;
    }

    // Отключает клиента (при graceful=true ждёт опустошения sendQueue).
    bool TCPServer::DisconnectClient(ClientId id, bool graceful)
    {
        auto it = _clients.find(id);
        if (it == _clients.end())
            return false;

        if (graceful && it->second.QueuedBytes() > 0)
        {
            it->second.pendingClose = true;
            if (!it->second.watchingWrite)
            {
                if (_selector.Modify(it->second.socket, true, true))
                {
                    it->second.watchingWrite = true;
                }
                else
                {
                    // Не удалось включить watchWrite для доотправки очереди — закрываем клиента немедленно.
                    const int modErr = GET_NET_ERROR();
                    CloseClientInternal(id, modErr);
                    SET_NET_ERROR(modErr);
                    return false;
                }
            }
            return true;
        }

        CloseClientInternal(id, 0);
        return true;
    }

    // Немедленно отключает всех активных клиентов.
    void TCPServer::DisconnectAll()
    {
        std::vector<ClientId> ids = GetClientIds();
        for (ClientId cid : ids)
            CloseClientInternal(cid, 0);
    }
	
	bool TCPServer::IsListening() const noexcept { return _isListening; }
	
    // Проверяет режим прослушивания напрямую в ядре ОС через SO_ACCEPTCONN (> 0 означает активный listen).
    bool TCPServer::Active() const noexcept
    {
        if (!_isListening || _socket.IsClosed())
            return false;

        return _socket.SockAccept() > 0;
    }

    std::string TCPServer::LocalAddress(bool includePort) const { return _socket.LocalAddress(includePort); }
    int         TCPServer::LocalPort() const                    { return _socket.LocalPort(); }

    bool TCPServer::HasClient(ClientId id) const noexcept
    {
        return _clients.find(id) != _clients.end();
    }

    // Возвращает константный указатель на внутренний Socket активного клиента (или nullptr).
    const Socket* TCPServer::GetClientSocket(ClientId id) const noexcept
    {
        auto it = _clients.find(id);
        if (it == _clients.end())
            return nullptr;
		
        return &it->second.socket;
    }

    // Заполняет структуру ClientInfo актуальными данными клиента, включая StartTime и SockUptime.
    bool TCPServer::GetClientInfo(ClientId id, ClientInfo& outInfo) const
    {
        auto it = _clients.find(id);
        if (it == _clients.end())
            return false;

        const ClientEntry& e  = it->second;
        outInfo.id            = e.id;
        outInfo.handle        = e.socket.SockHandle();
        outInfo.ip            = e.ip;
        outInfo.port          = e.port;
        outInfo.connectedAt   = e.socket.StartTime();
        outInfo.uptime        = e.socket.SockUptime();
        outInfo.bytesSent     = e.socket.BytesSent();
        outInfo.bytesReceived = e.socket.BytesRecv();
        outInfo.queuedToSend  = e.QueuedBytes();
        outInfo.pendingClose  = e.pendingClose;
        return true;
    }

    // Возвращает вектор идентификаторов всех текущих клиентов.
    std::vector<ClientId> TCPServer::GetClientIds() const
    {
        std::vector<ClientId> ids;
        ids.reserve(_clients.size());
        for (const auto& [cid, _] : _clients)
            ids.push_back(cid);
        return ids;
    }
	
	// Возвращает текущее количество подключённых клиентов в Event Loop.
	size_t TCPServer::ClientCount() const noexcept { return _clients.size(); }

    // Возвращает актуальный снимок статистики сервера.
    ServerStats TCPServer::Stats() const noexcept
    {
        ServerStats snapshot = _stats;
        snapshot.activeClients = _clients.size();
        return snapshot;
    }
	
	// Возвращает время последнего запуска сервера.
	other::time::DateTime TCPServer::StartTime() const noexcept { return _stats.startedAt; }
	
    // Возвращает длительность работы сервера с момента запуска.
    other::time::DateTime TCPServer::Uptime() const noexcept
    {
        if (!_isListening || _stats.startedAt.Ticks() == 0)
            return other::time::DateTime::Zero;
		
        return other::time::DateTime::Now() - _stats.startedAt;
    }

    bool TCPServer::SetExclusiveAddressUse(bool exclusive) noexcept { return _socket.SetExclusiveAddressUse(exclusive); }
    bool TCPServer::IsExclusiveAddressUse() const noexcept          { return _socket.IsExclusiveAddressUse(); }
	
	// Возвращает ссылку на `Socket`.
    Socket& TCPServer::SockInternal() noexcept { return _socket; }
    const Socket& TCPServer::SockInternal() const noexcept { return _socket; }
	
    // Возвращает ссылку на `SocketSelector`.
	SocketSelector& TCPServer::SockSelector() noexcept { return _selector; }
    const SocketSelector& TCPServer::SockSelector() const noexcept { return _selector; }

    // Формирует подробный текстовый дамп состояния TCPServer в виде строки.
    std::string TCPServer::Dump() const
    {
        std::ostringstream stream;
        auto boolStr = [](bool v) noexcept -> const char* { return v ? "true" : "false"; };

        stream << "=== TCPServer Dump ===\n";
        stream << "IsListening        : " << boolStr(_isListening) << '\n';
        stream << "ListenerRegistered : " << boolStr(_listenerRegistered) << '\n';
        stream << "ListenerPaused     : " << boolStr(_listenerPaused) << '\n';
        stream << "StopRequested      : " << boolStr(_stopRequested.load(std::memory_order_acquire)) << '\n';
        stream << "NextClientId       : " << _nextClientId << '\n';
        stream << "ActiveClients      : " << _clients.size() << '\n';
        stream << "[ServerConfig]\n";
        stream << "  maxClients          = " << _config.maxClients << '\n';
        stream << "  readChunkSize       = " << _config.readChunkSize << '\n';
        stream << "  maxClientSendQueue  = " << _config.maxClientSendQueue << '\n';
        stream << "  maxEventsPerPoll    = " << _config.maxEventsPerPoll << '\n';
        stream << "  reuseAddress        = " << boolStr(_config.reuseAddress) << '\n';
        stream << "  exclusiveAddressUse = " << boolStr(_config.exclusiveAddressUse) << '\n';
        stream << "  dualStack           = " << boolStr(_config.dualStack) << '\n';
        stream << "  noDelay             = " << boolStr(_config.noDelay) << '\n';
        stream << "  keepAlive           = " << boolStr(_config.keepAlive) << '\n';
        stream << "[ServerStats]\n";
        stream << "  activeClients       = " << _stats.activeClients << '\n';
        stream << "  totalAccepted       = " << _stats.totalAccepted << '\n';
        stream << "  totalDisconnected   = " << _stats.totalDisconnected << '\n';
        stream << "  totalRejected       = " << _stats.totalRejected << '\n';
        stream << "  totalBytesSent      = " << _stats.totalBytesSent << '\n';
        stream << "  totalBytesReceived  = " << _stats.totalBytesReceived << '\n';

        for (const auto& [id, entry] : _clients)
        {
            stream << "  Client #" << id
                   << " handle=" << static_cast<int64_t>(entry.socket.SockHandle())
                   << " remote=" << entry.ip << ':' << entry.port
                   << " queued=" << entry.QueuedBytes()
                   << " watchingWrite=" << boolStr(entry.watchingWrite)
                   << " pendingClose=" << boolStr(entry.pendingClose)
                   << " sent=" << entry.socket.BytesSent()
                   << " recv=" << entry.socket.BytesRecv() << '\n';
        }

        stream << _socket.Dump();
        stream << _selector.Dump();
         return stream.str();
    }
}
