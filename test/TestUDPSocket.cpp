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
#include "Utils.h"

#include <cstring>
#include <exception>
#include <iostream>
#include <locale>
#include <string>
#include <vector>


namespace
{
    using namespace other::net::sockets;

    /**
     * @class TestRunner
     * @brief Вспомогательный регистратор проверок в стиле `libother` с подсчётом сценариев и расшифровкой кодов ошибок.
     */
    class TestRunner
    {
    private:
        size_t      _totalPassed    = 0; ///< Общее число пройденных проверок.
        size_t      _totalFailed    = 0; ///< Общее число проваленных проверок.
        size_t      _suitesPassed   = 0; ///< Число успешно пройденных сценариев.
        size_t      _suitesFailed   = 0; ///< Число сценариев с ошибками.
        size_t      _curSuiteFailed = 0; ///< Число ошибок в текущем сценарии.
        std::string _curSuiteName;       ///< Название текущего сценария.

    public:
        /** @brief Открывает новый тестовый сценарий. @param [in] name Название сценария. */
        void BeginSuite(const std::string& name)
        {
            _curSuiteName   = name;
            _curSuiteFailed = 0;
            std::cout << "\n========================================================================\n"
                      << "[TEST] " << name << '\n'
                      << "========================================================================\n";
        }

        /** @brief Завершает текущий тестовый сценарий и выводит его итог. */
        void EndSuite()
        {
            if (_curSuiteFailed == 0)
            {
                ++_suitesPassed;
                std::cout << "[SUITE OK]     " << _curSuiteName << '\n';
            }
            else
            {
                ++_suitesFailed;
                std::cerr << "[SUITE FAILED] " << _curSuiteName
                          << " (ошибок: " << _curSuiteFailed << ")\n";
            }
        }

        /** @brief Печатает информационное сообщение внутри сценария. @param [in] message Текст сообщения. */
        void Info(const std::string& message) const
        {
            std::cout << "  [INFO] " << message << '\n';
        }

        /**
         * @brief Проверяет утверждение и логирует `[PASS]` или `[FAIL]` с кодом сетевой ошибки.
         * @param [in] condition Проверяемое условие.
         * @param [in] message   Описание проверки.
         * @param [in] errCode   Опциональный код ошибки ОС.
         * @return Значение `condition`.
         */
        bool Check(bool condition, const std::string& message, int errCode = 0)
        {
            if (condition)
            {
                ++_totalPassed;
                std::cout << "  [PASS] " << message << '\n';
                return true;
            }

            ++_totalFailed;
            ++_curSuiteFailed;
            std::cerr << "  [FAIL] " << message;
            const int code = (errCode != 0) ? errCode : GET_NET_ERROR();
            if (code != 0)
            {
                std::cerr << " | error=" << code << " (" << SocketErrorToString(code) << ")";
            }
            std::cerr << '\n';
            return false;
        }

        /**
         * @brief Выводит итоговый отчёт по всем сценариям.
         * @return `0`, если все проверки успешны; `1` при наличии ошибок.
         */
        int PrintSummary() const
        {
            std::cout << "\n########################################################################\n"
                      << "  ИТОГОВЫЙ ОТЧЁТ ТЕСТИРОВАНИЯ UDPSocket\n"
                      << "  Сценариев OK:    " << _suitesPassed << '\n'
                      << "  Сценариев FAIL:  " << _suitesFailed << '\n'
                      << "  Проверок PASS:   " << _totalPassed << '\n'
                      << "  Проверок FAIL:   " << _totalFailed << '\n'
                      << "########################################################################\n";

            return (_totalFailed == 0 && _suitesFailed == 0) ? 0 : 1;
        }
    };


    ///////////////////////////////////////////////////////////////////////////
    ///  1. КОНСТРУКТОРЫ, ЭФЕМЕРНЫЙ ПОРТ 0, ПЕРЕМЕЩЕНИЕ И ЗАКРЫТИЕ          ///
    ///////////////////////////////////////////////////////////////////////////

    void TestConstructorsAndLifecycle(TestRunner& tr)
    {
        tr.BeginSuite("1. Конструкторы, эфемерный порт 0, перемещение и закрытие");

        // Пустой сокет по умолчанию.
        UDPSocket emptyUdp;
        tr.Check(!emptyUdp.IsCreated() && emptyUdp.IsClosed(),
                 "Конструктор по умолчанию: IsCreated() == false и IsClosed() == true");
        tr.Check(emptyUdp.AddressFamily() == 0 && emptyUdp.LocalPort() == -1,
                 "Пустой сокет: AddressFamily() == 0 и LocalPort() == -1");

        // Непривязанный клиентский сокет (port < 0).
        UDPSocket unbound(-1, "", AF_INET);
        tr.Check(unbound.IsCreated() && !unbound.IsClosed(),
                 "UDPSocket(-1): создан непривязанный IPv4 UDP-сокет");
        tr.Check(unbound.AddressFamily() == AF_INET,
                 "UDPSocket(-1): AddressFamily() == AF_INET");

        // Привязка к эфемерному порту 0 на loopback.
        UDPSocket ephemeral(0, "127.0.0.1", AF_INET);
        tr.Check(ephemeral.IsCreated(),
                 "UDPSocket(0, \"127.0.0.1\"): привязка к эфемерному порту 0 успешна");
        tr.Check(ephemeral.LocalPort() > 0 && ephemeral.LocalAddress() == "127.0.0.1",
                 "UDPSocket(0): ОС назначила валидный локальный порт (" + std::to_string(ephemeral.LocalPort()) + ")");

        // Перемещение конструктором и присваиванием.
        const int savedPort = ephemeral.LocalPort();
        UDPSocket moved(std::move(ephemeral));
        tr.Check(moved.IsCreated() && moved.LocalPort() == savedPort && ephemeral.IsClosed(),
                 "Move-конструктор перенёс владение и обнулил исходный объект");

        UDPSocket assigned;
        assigned = std::move(moved);
        tr.Check(assigned.IsCreated() && assigned.LocalPort() == savedPort && moved.IsClosed(),
                 "Move-присваивание перенесло владение и обнулило исходный объект");

        // Оборачивание готового Socket&&.
        Socket rawSock(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        UDPSocket wrapped(std::move(rawSock));
        tr.Check(wrapped.IsCreated() && rawSock.IsClosed(),
                 "Конструктор UDPSocket(Socket&&) корректно принял дескриптор");

        // Закрытие Close() и повторный вызов Close().
        tr.Check(assigned.Close() && assigned.IsClosed(),
                 "Close() закрыл сокет и перевёл IsClosed() в true");
        tr.Check(!assigned.Close() && GET_NET_ERROR() == SOCK_EBADF,
                 "Повторный Close() вернул false и выставил SOCK_EBADF");

        // Dispose() на уже закрытом сокете возвращает true.
        tr.Check(assigned.Dispose(),
                 "Dispose() на закрытом сокете безопасен и возвращает true");

        // Неверный порт в конструкторе -> сокет закрыт и код ошибки сохранён.
        UDPSocket badPort(99999, "127.0.0.1", AF_INET);
        tr.Check(!badPort.IsCreated() && badPort.IsClosed() && GET_NET_ERROR() == SOCK_EINVAL,
                 "UDPSocket(99999): при сбое Bind сокет закрыт и код SOCK_EINVAL сохранён");

        tr.EndSuite();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///  2. РЕЖИМ ДАТАГРАММ (SendTo / RecvFrom, ПЕРЕГРУЗКИ И СЧЁТЧИКИ)      ///
    ///////////////////////////////////////////////////////////////////////////

    void TestDatagramMode(TestRunner& tr)
    {
        tr.BeginSuite("2. Режим датаграмм (SendTo / RecvFrom, string/vector, счётчики)");

        UDPSocket server(0, "127.0.0.1", AF_INET);
        UDPSocket client(0, "127.0.0.1", AF_INET);
        if (!tr.Check(server.IsCreated() && client.IsCreated(), "Созданы и привязаны server и client (IPv4)"))
        {
            tr.EndSuite();
            return;
        }

        tr.Check(server.SetRecvTimeout(2000) == 0 && client.SetRecvTimeout(2000) == 0,
                 "Установлен таймаут приёма 2000 мс");

        const int serverPort = server.LocalPort();
        const int clientPort = client.LocalPort();

        // 2.1. Отправка строки через SendTo(std::string) и приём через RecvFrom.
        const std::string msg1 = "Hello UDP from libother!";
        const int sent1 = client.SendTo(msg1, "127.0.0.1", serverPort);
        tr.Check(sent1 == static_cast<int>(msg1.size()),
                 "SendTo(std::string) отправил всю датаграмму (" + std::to_string(sent1) + " байт)");

        tr.Check(server.PollRead(1000),
                 "server.PollRead(1000) обнаружил входящую датаграмму");
        tr.Check(server.Available() >= static_cast<int>(msg1.size()),
                 "server.Available() >= размера датаграммы");

        char        buf[256] = {};
        std::string fromIp;
        int         fromPort = 0;
        const int   recv1    = server.RecvFrom(buf, sizeof(buf), fromIp, fromPort);
        tr.Check(recv1 == static_cast<int>(msg1.size()) && std::string(buf, static_cast<size_t>(recv1)) == msg1,
                 "RecvFrom принял точное содержимое датаграммы");
        tr.Check(fromIp == "127.0.0.1" && fromPort == clientPort,
                 "RecvFrom корректно определил отправителя (" + fromIp + ":" + std::to_string(fromPort) + ")");

        // 2.2. Ответ бинарным вектором через SendTo(std::vector<uint8_t>).
        const std::vector<uint8_t> binReply = { 0xDE, 0xAD, 0xBE, 0xEF, 0x00, 0x42 };
        const int sent2 = server.SendTo(binReply, fromIp, fromPort);
        tr.Check(sent2 == static_cast<int>(binReply.size()),
                 "SendTo(std::vector<uint8_t>) отправил бинарный ответ");

        std::string srvIp;
        int         srvPort = 0;
        const int   recv2   = client.RecvFrom(buf, sizeof(buf), srvIp, srvPort);
        tr.Check(recv2 == static_cast<int>(binReply.size()) &&
                     std::memcmp(buf, binReply.data(), binReply.size()) == 0,
                 "Клиент принял бинарный ответ с нулевым байтом без искажений");
        tr.Check(srvIp == "127.0.0.1" && srvPort == serverPort,
                 "Клиент определил адрес и порт сервера");

        // 2.3. Проверка счётчиков BytesSent / BytesRecv.
        tr.Check(client.BytesSent() == msg1.size() && client.BytesRecv() == binReply.size(),
                 "Счётчики клиента BytesSent/BytesRecv совпадают с реальным трафиком");
        tr.Check(server.BytesRecv() == msg1.size() && server.BytesSent() == binReply.size(),
                 "Счётчики сервера BytesRecv/BytesSent совпадают с реальным трафиком");

        tr.EndSuite();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///  3. СОЕДИНЁННЫЙ РЕЖИМ (Connect / Send / Recv) И IPv6 DUAL-STACK     ///
    ///////////////////////////////////////////////////////////////////////////

    void TestConnectedModeAndIPv6(TestRunner& tr)
    {
        tr.BeginSuite("3. Соединённый режим (Connect / Send / Recv) и IPv6");

        UDPSocket peerA(0, "127.0.0.1", AF_INET);
        UDPSocket peerB(0, "127.0.0.1", AF_INET);
        if (!tr.Check(peerA.IsCreated() && peerB.IsCreated(), "Созданы peerA и peerB (IPv4)"))
        {
            tr.EndSuite();
            return;
        }

        peerA.SetRecvTimeout(2000);
        peerB.SetRecvTimeout(2000);

        tr.Check(peerA.Connect("127.0.0.1", peerB.LocalPort()),
                 "peerA.Connect() к peerB успешен");
        tr.Check(peerB.Connect("127.0.0.1", peerA.LocalPort()),
                 "peerB.Connect() к peerA успешен");
        tr.Check(peerA.RemoteAddress() == "127.0.0.1" && peerA.RemotePort() == peerB.LocalPort(),
                 "peerA.RemoteAddress() / RemotePort() соответствуют peerB");

        const std::string ping = "CONNECTED_PING";
        tr.Check(peerA.Send(ping) == static_cast<int>(ping.size()),
                 "peerA.Send(std::string) в соединённом режиме успешен");

        char      buf[64] = {};
        const int nRecv   = peerB.Recv(buf, sizeof(buf));
        tr.Check(nRecv == static_cast<int>(ping.size()) && std::string(buf, static_cast<size_t>(nRecv)) == ping,
                 "peerB.Recv() получил CONNECTED_PING");

        const std::vector<uint8_t> pong = { 'P', 'O', 'N', 'G' };
        tr.Check(peerB.Send(pong) == 4,
                 "peerB.Send(std::vector<uint8_t>) отправил PONG");
        const int nPong = peerA.Recv(buf, sizeof(buf));
        tr.Check(nPong == 4 && std::memcmp(buf, "PONG", 4) == 0,
                 "peerA.Recv() получил PONG");

        // Проверка IPv6 (если стек IPv6 доступен в ОС).
        if (Socket::SupportsIPv6())
        {
            UDPSocket v6Server(0, "", AF_INET6);
            UDPSocket v6Client(-1, "", AF_INET6);
            if (tr.Check(v6Server.IsCreated() && v6Client.IsCreated(),
                         "IPv6 UDPSocket(0, \"\", AF_INET6) создан с дефолтным пустым адресом"))
            {
                v6Server.SetRecvTimeout(2000);
                const std::string v6Msg = "Hello IPv6 UDP!";
                const int         sent  = v6Client.SendTo(v6Msg, "::1", v6Server.LocalPort());
                tr.Check(sent == static_cast<int>(v6Msg.size()),
                         "IPv6 SendTo на ::1 успешен");

                std::string ip6;
                int         port6 = 0;
                const int   recvd = v6Server.RecvFrom(buf, sizeof(buf), ip6, port6);
                tr.Check(recvd == static_cast<int>(v6Msg.size()) &&
                             std::string(buf, static_cast<size_t>(recvd)) == v6Msg && port6 > 0,
                         "IPv6 RecvFrom принял датаграмму от [" + ip6 + "]:" + std::to_string(port6));
            }
        }
        else
        {
            tr.Info("IPv6 не поддерживается в текущей ОС — блок IPv6 пропущен.");
        }

        tr.EndSuite();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///  4. ОПЦИИ СОКЕТА: ТАЙМАУТЫ, БУФЕРЫ, TTL, BROADCAST, PKTINFO, POLL   ///
    ///////////////////////////////////////////////////////////////////////////

    void TestSocketOptions(TestRunner& tr)
    {
        tr.BeginSuite("4. Опции сокета: таймауты, буферы, TTL, Broadcast, PKTINFO, Non-Blocking");

        UDPSocket udp(0, "127.0.0.1", AF_INET);
        if (!tr.Check(udp.IsCreated(), "Создан IPv4 UDP-сокет для проверки опций"))
        {
            tr.EndSuite();
            return;
        }

        // Таймауты.
        tr.Check(udp.SetRecvTimeout(150) == 0 && udp.GetRecvTimeout() >= 100,
                 "SetRecvTimeout(150) / GetRecvTimeout() работают корректно");
        tr.Check(udp.SetSendTimeout(300) == 0 && udp.GetSendTimeout() >= 250,
                 "SetSendTimeout(300) / GetSendTimeout() работают корректно");

        // Реальный таймаут приёма на пустом сокете.
        char        tmp[16] = {};
        std::string ip;
        int         port = 0;
        tr.Check(udp.RecvFrom(tmp, sizeof(tmp), ip, port) == -1 && ip.empty() && port == 0,
                 "RecvFrom на пустом сокете завершился по таймауту и очистил outIp/outPort");

        // Буферы ядра.
        tr.Check(udp.SetSendBufferSize(65536) == 0 && udp.GetSendBufferSize() >= 65536,
                 "SetSendBufferSize / GetSendBufferSize работают корректно");
        tr.Check(udp.SetRecvBufferSize(65536) == 0 && udp.GetRecvBufferSize() >= 65536,
                 "SetRecvBufferSize / GetRecvBufferSize работают корректно");

        // Unicast TTL.
        tr.Check(udp.SetTtl(42) && udp.GetTtl() == 42,
                 "SetTtl(42) / GetTtl() == 42");
        tr.Check(!udp.SetTtl(300) && GET_NET_ERROR() == SOCK_EINVAL,
                 "SetTtl(300) отклонён с SOCK_EINVAL");

        // Broadcast.
        tr.Check(udp.SetBroadcast(true) && udp.IsBroadcast(),
                 "SetBroadcast(true) / IsBroadcast() == true");
        tr.Check(udp.SetBroadcast(false) && !udp.IsBroadcast(),
                 "SetBroadcast(false) / IsBroadcast() == false");

        // PKTINFO (IPv4 и IPv6).
        tr.Check(udp.EnablePacketInfo(true) && udp.IsPacketInfoEnabled(),
                 "IPv4 EnablePacketInfo(true) / IsPacketInfoEnabled() == true");
        tr.Check(udp.EnablePacketInfo(false) && !udp.IsPacketInfoEnabled(),
                 "IPv4 EnablePacketInfo(false) / IsPacketInfoEnabled() == false");

        if (Socket::SupportsIPv6())
        {
            UDPSocket udp6(-1, "", AF_INET6);
            if (udp6.IsCreated())
            {
                tr.Check(udp6.EnablePacketInfo(true) && udp6.IsPacketInfoEnabled(),
                         "IPv6 EnablePacketInfo(true) / IsPacketInfoEnabled() == true (IPV6_RECVPKTINFO / IPV6_PKTINFO)");
                tr.Check(udp6.EnablePacketInfo(false) && !udp6.IsPacketInfoEnabled(),
                         "IPv6 EnablePacketInfo(false) / IsPacketInfoEnabled() == false");
            }
        }

        // Неблокирующий режим и PollWrite/PollRead.
        tr.Check(udp.SetBlocking(false) && !udp.IsBlocking(),
                 "SetBlocking(false) / IsBlocking() == false");
        tr.Check(udp.PollWrite(100) && !udp.PollRead(10),
                 "PollWrite(100) == true, PollRead(10) == false на пустом сокете");
        tr.Check(udp.RecvFrom(tmp, sizeof(tmp), ip, port) == -1 && GET_NET_ERROR() == SOCK_EWOULDBLOCK,
                 "Неблокирующий RecvFrom на пустом сокете вернул -1 и SOCK_EWOULDBLOCK");

        tr.EndSuite();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///  5. МУЛЬТИКАСТ (TTL, LOOPBACK, INTERFACE, JOIN / LEAVE)             ///
    ///////////////////////////////////////////////////////////////////////////

    void TestMulticast(TestRunner& tr)
    {
        tr.BeginSuite("5. Мультикаст (TTL, Loopback, Interface, Join / Leave)");

        UDPSocket mcast(0, "0.0.0.0", AF_INET);
        if (!tr.Check(mcast.IsCreated(), "Создан IPv4 UDP-сокет для проверки мультикаста"))
        {
            tr.EndSuite();
            return;
        }

        // Multicast TTL.
        tr.Check(mcast.SetMulticastTTL(5) && mcast.GetMulticastTTL() == 5,
                 "SetMulticastTTL(5) / GetMulticastTTL() == 5");
        tr.Check(!mcast.SetMulticastTTL(-1) && GET_NET_ERROR() == SOCK_EINVAL,
                 "SetMulticastTTL(-1) отклонён с SOCK_EINVAL");
        tr.Check(!mcast.SetMulticastTTL(256) && GET_NET_ERROR() == SOCK_EINVAL,
                 "SetMulticastTTL(256) отклонён с SOCK_EINVAL");

        // Multicast Loopback.
        tr.Check(mcast.SetMulticastLoop(true) && mcast.IsMulticastLoop(),
                 "SetMulticastLoop(true) / IsMulticastLoop() == true");
        tr.Check(mcast.SetMulticastLoop(false) && !mcast.IsMulticastLoop(),
                 "SetMulticastLoop(false) / IsMulticastLoop() == false");

        // Multicast Interface (loopback и некорректный адрес).
        tr.Check(mcast.SetMulticastInterface("127.0.0.1"),
                 "SetMulticastInterface(\"127.0.0.1\") успешен");
        tr.Check(!mcast.SetMulticastInterface("not_an_ip") && GET_NET_ERROR() == SOCK_EINVAL,
                 "SetMulticastInterface(\"not_an_ip\") отклонён с SOCK_EINVAL");

        // Join / Leave на loopback (на изолированных контейнерах без multicast-маршрута может вернуть ENODEV).
        const bool joined = mcast.JoinMulticastGroup("239.255.42.99", "127.0.0.1");
        if (joined)
        {
            tr.Check(true, "JoinMulticastGroup(\"239.255.42.99\", \"127.0.0.1\") успешен");
            tr.Check(mcast.LeaveMulticastGroup("239.255.42.99", "127.0.0.1"),
                     "LeaveMulticastGroup(\"239.255.42.99\", \"127.0.0.1\") успешен");
        }
        else
        {
            tr.Info("JoinMulticastGroup пропущен в этой среде (код ОС: " +
                    std::to_string(GET_NET_ERROR()) + " — " + SocketErrorToString(GET_NET_ERROR()) + ").");
        }

        // Невалидный multicast-адрес.
        tr.Check(!mcast.JoinMulticastGroup("invalid_group") && GET_NET_ERROR() == SOCK_EINVAL,
                 "JoinMulticastGroup(\"invalid_group\") отклонён с SOCK_EINVAL");

        tr.EndSuite();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///  6. НЕГАТИВНЫЕ ПРОВЕРКИ: ЗАКРЫТЫЙ СОКЕТ И НЕВЕРНЫЕ АРГУМЕНТЫ        ///
    ///////////////////////////////////////////////////////////////////////////

    void TestClosedAndInvalidArgs(TestRunner& tr)
    {
        tr.BeginSuite("6. Негативные проверки: закрытый сокет и неверные аргументы");

        UDPSocket   closed;
        char        buf[16] = {};
        std::string ip      = "dirty";
        int         port    = 1234;

        tr.Check(closed.Send("abc", 3) == -1 && GET_NET_ERROR() == SOCK_EBADF,
                 "Send() на закрытом сокете -> -1 и SOCK_EBADF");
        tr.Check(closed.Send(std::string("abc")) == -1 && GET_NET_ERROR() == SOCK_EBADF,
                 "Send(std::string) на закрытом сокете -> -1 и SOCK_EBADF");
        tr.Check(closed.Recv(buf, sizeof(buf)) == -1 && GET_NET_ERROR() == SOCK_EBADF,
                 "Recv() на закрытом сокете -> -1 и SOCK_EBADF");
        tr.Check(closed.SendTo("abc", 3, "127.0.0.1", 12345) == -1 && GET_NET_ERROR() == SOCK_EBADF,
                 "SendTo() на закрытом сокете -> -1 и SOCK_EBADF");
        tr.Check(closed.RecvFrom(buf, sizeof(buf), ip, port) == -1 &&
                     GET_NET_ERROR() == SOCK_EBADF && ip.empty() && port == 0,
                 "RecvFrom() на закрытом сокете -> -1, SOCK_EBADF и очистка outIp/outPort");
        tr.Check(!closed.EnablePacketInfo(true) && GET_NET_ERROR() == SOCK_EBADF,
                 "EnablePacketInfo() на закрытом сокете -> false и SOCK_EBADF");
        tr.Check(!closed.IsPacketInfoEnabled() && GET_NET_ERROR() == SOCK_EBADF,
                 "IsPacketInfoEnabled() на закрытом сокете -> false и SOCK_EBADF");

        UDPSocket open(-1, "", AF_INET);
        tr.Check(open.Send(nullptr, 5) == -1 && GET_NET_ERROR() == SOCK_EINVAL,
                 "Send(nullptr, 5) -> -1 и SOCK_EINVAL");
        tr.Check(open.Send("abc", -5) == -1 && GET_NET_ERROR() == SOCK_EINVAL,
                 "Send(\"abc\", -5) -> -1 и SOCK_EINVAL");
        tr.Check(open.Recv(nullptr, 5) == -1 && GET_NET_ERROR() == SOCK_EINVAL,
                 "Recv(nullptr, 5) -> -1 и SOCK_EINVAL");
        tr.Check(open.RecvFrom(buf, 0, ip, port) == -1 && GET_NET_ERROR() == SOCK_EINVAL,
                 "RecvFrom(buf, 0, ...) -> -1 и SOCK_EINVAL");
        tr.Check(open.SendTo("abc", 3, "127.0.0.1", -1) == -1 && GET_NET_ERROR() == SOCK_EINVAL,
                 "SendTo(..., port=-1) -> -1 и SOCK_EINVAL");
        tr.Check(open.SendTo("abc", 3, "127.0.0.1", 70000) == -1 && GET_NET_ERROR() == SOCK_EINVAL,
                 "SendTo(..., port=70000) -> -1 и SOCK_EINVAL");

        tr.EndSuite();
    }
} // anonymous namespace


int main()
{
    other::utils::InitConsoleUtf8();
    TestRunner tr;

    std::cout << "Запуск набора тестов UDPSocket...\n"
              << "Платформа: "
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
              << "Windows (Winsock2)\n";
#else
              << "Linux (POSIX)\n";
#endif

    try
    {
        TestConstructorsAndLifecycle(tr);
        TestDatagramMode(tr);
        TestConnectedModeAndIPv6(tr);
        TestSocketOptions(tr);
        TestMulticast(tr);
        TestClosedAndInvalidArgs(tr);
    }
    catch (const std::exception& ex)
    {
        std::cerr << "\n[FATAL EXCEPTION] Неперехваченное std::exception: " << ex.what() << '\n';
        return 1;
    }
    catch (...)
    {
        std::cerr << "\n[FATAL EXCEPTION] Неперехваченное неизвестное исключение.\n";
        return 1;
    }

    return tr.PrintSummary();
}