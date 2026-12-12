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

#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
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
        size_t      _totalPassed = 0; ///< Общее число пройденных проверок.
        size_t      _totalFailed = 0; ///< Общее число проваленных проверок.
        size_t      _suitesPassed = 0; ///< Число успешно пройденных сценариев.
        size_t      _suitesFailed = 0; ///< Число сценариев с ошибками.
        size_t      _curSuiteFailed = 0; ///< Число ошибок в текущем сценарии.
        std::string _curSuiteName;       ///< Название текущего сценария.

    public:
        /** @brief Открывает новый тестовый сценарий. @param [in] name Название сценария. */
        void BeginSuite(const std::string& name)
        {
            _curSuiteName = name;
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
                << "  ИТОГОВЫЙ ОТЧЁТ ТЕСТИРОВАНИЯ UnixSocket\n"
                << "  Сценариев OK:    " << _suitesPassed << '\n'
                << "  Сценариев FAIL:  " << _suitesFailed << '\n'
                << "  Проверок PASS:   " << _totalPassed << '\n'
                << "  Проверок FAIL:   " << _totalFailed << '\n'
                << "########################################################################\n";

            return (_totalFailed == 0 && _suitesFailed == 0) ? 0 : 1;
        }
    };

    /**
     * @brief Формирует короткий путь во временной директории ОС для тестового файла Unix-сокета.
     * @param [in] name Имя файла сокета.
     * @return Полный путь (гарантированно короче `UnixSocket::MaxPathLength()`).
     */
    std::string MakeTempSockPath(const std::string& name)
    {
        const std::filesystem::path dir = std::filesystem::temp_directory_path();
        return (dir / name).string();
    }


    /**
     * @brief Проверяет существование файла Unix-сокета на Windows и Linux.
     * @param [in] path Путь к файлу сокета.
     * @return `true`, если запись существует в файловой системе.
     * @note На Windows файл AF_UNIX является NTFS reparse point (`IO_REPARSE_TAG_AF_UNIX`),
     *       из-за чего `std::filesystem::exists()` бросает `ERROR_CANT_ACCESS_FILE`.
     */
    bool SocketFileExists(const std::string& path) noexcept
    {
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        return (::GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES);
#else
        std::error_code ec;
        return std::filesystem::exists(path, ec);
#endif
    }

    ///////////////////////////////////////////////////////////////////////////
    ///  1. КОНСТРУКТОРЫ, ПЕРЕМЕЩЕНИЕ, АВТОУДАЛЕНИЕ ФАЙЛА И ЗАКРЫТИЕ        ///
    ///////////////////////////////////////////////////////////////////////////

    void TestConstructorsMoveAndAutoUnlink(TestRunner& tr)
    {
        tr.BeginSuite("1. Конструкторы, перемещение, автоудаление файла и закрытие");

        UnixSocket emptySock;
        tr.Check(!emptySock.IsCreated() && emptySock.IsClosed(),
            "Конструктор по умолчанию: IsCreated() == false и IsClosed() == true");
        tr.Check(emptySock.SocketType() == 0 && emptySock.BoundPath().empty(),
            "Пустой сокет: SocketType() == 0 и BoundPath() пустой");
        tr.Check(UnixSocket::MaxPathLength() >= 100,
            "MaxPathLength() >= 100 (" + std::to_string(UnixSocket::MaxPathLength()) + " байт)");

        const std::string sockPath = MakeTempSockPath("libother_unix_life.sock");
        UnixSocket::UnlinkPath(sockPath);

        {
            UnixSocket server = UnixSocket::CreateServer(sockPath);
            if (tr.Check(server.IsCreated(), "CreateServer() создал и привязал потоковый Unix-сокет"))
            {
                tr.Check(server.SocketType() == SOCK_STREAM,
                    "SocketType() == SOCK_STREAM");
                tr.Check(server.BoundPath() == sockPath && server.LocalPath() == sockPath,
                    "BoundPath() и LocalPath() совпадают с путём файла сокета");
                tr.Check(SocketFileExists(sockPath),
                    "Файл сокета реально создан в файловой системе");

                // Move-конструктор не должен удалять файл сокета при разрушении перемещённого объекта.
                UnixSocket moved(std::move(server));
                tr.Check(moved.IsCreated() && server.IsClosed() && SocketFileExists(sockPath),
                    "Move-конструктор перенёс владение и сохранил файл сокета");

                UnixSocket assigned;
                assigned = std::move(moved);
                tr.Check(assigned.IsCreated() && moved.IsClosed() && SocketFileExists(sockPath),
                    "Move-присваивание перенесло владение и сохранило файл сокета");

                // Явный Close() должен закрыть сокет и удалить файл (autoUnlink == true).
                tr.Check(assigned.Close() && assigned.IsClosed(),
                    "Close() закрыл сокет");
                tr.Check(!SocketFileExists(sockPath),
                    "Close() автоматически удалил файл сокета с диска (autoUnlink)");
                tr.Check(!assigned.Close() && GET_NET_ERROR() == SOCK_EBADF,
                    "Повторный Close() вернул false и выставил SOCK_EBADF");
            }
        }

        // Проверка autoUnlink == false (файл остаётся на диске, затем удаляется через UnlinkPath).
        {
            UnixSocket keepServer = UnixSocket::CreateServer(sockPath, SOMAXCONN, true, false);
            tr.Check(keepServer.IsCreated() && !keepServer.IsAutoUnlink(),
                "CreateServer(..., autoUnlink=false) создан корректно");
        }
        tr.Check(SocketFileExists(sockPath),
            "При autoUnlink == false файл сокета остался на диске после деструктора");
        tr.Check(UnixSocket::UnlinkPath(sockPath) && !SocketFileExists(sockPath),
            "UnlinkPath() успешно удалил оставшийся файл сокета");

        tr.EndSuite();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///  2. ПОТОКОВЫЙ ОБМЕН (SOCK_STREAM): SERVER / CLIENT / SENDALL        ///
    ///////////////////////////////////////////////////////////////////////////

    void TestStreamServerClient(TestRunner& tr)
    {
        tr.BeginSuite("2. Потоковый обмен (SOCK_STREAM): CreateServer / CreateClient / Send / Recv");

        const std::string sockPath = MakeTempSockPath("libother_unix_stream.sock");
        UnixSocket server = UnixSocket::CreateServer(sockPath);
        if (!tr.Check(server.IsCreated(), "Сервер AF_UNIX создан по пути " + sockPath))
        {
            tr.EndSuite();
            return;
        }

        UnixSocket client = UnixSocket::CreateClient(sockPath);
        if (!tr.Check(client.IsCreated(), "Клиент AF_UNIX успешно подключился к серверу"))
        {
            tr.EndSuite();
            return;
        }

        tr.Check(server.PollRead(1000),
            "server.PollRead(1000) зафиксировал входящее подключение");

        UnixSocket accepted = server.Accept();
        if (!tr.Check(accepted.IsCreated() && !accepted.IsAutoUnlink(),
            "server.Accept() принял клиента (autoUnlink == false на клиентском сокете)"))
        {
            tr.EndSuite();
            return;
        }

        accepted.SetRecvTimeout(2000);
        client.SetRecvTimeout(2000);

        // 2.1. Передача строки клиент -> сервер.
        const std::string hello = "Hello Unix IPC from libother!";
        tr.Check(client.Send(hello) == static_cast<int>(hello.size()),
            "client.Send(std::string) отправил сообщение (" + std::to_string(hello.size()) + " байт)");

        tr.Check(accepted.PollRead(1000) && accepted.Available() >= static_cast<int>(hello.size()),
            "accepted.PollRead() и Available() подтвердили наличие данных");

        char buf[128] = {};
        tr.Check(accepted.RecvAll(buf, static_cast<int>(hello.size())) &&
            std::string(buf, hello.size()) == hello,
            "accepted.RecvAll() получил точную строку");

        // 2.2. Передача бинарного вектора сервер -> клиент.
        const std::vector<uint8_t> reply = { 0x01, 0x00, 0xFE, 0xCA, 0x42, 0x99 };
        tr.Check(accepted.Send(reply) == static_cast<int>(reply.size()),
            "accepted.Send(std::vector<uint8_t>) отправил бинарный ответ");

        std::vector<uint8_t> rxReply(reply.size(), 0);
        tr.Check(client.RecvAll(reinterpret_cast<char*>(rxReply.data()), static_cast<int>(rxReply.size())) &&
            rxReply == reply,
            "client.RecvAll() получил бинарный ответ с нулевым байтом без искажений");

        // 2.3. Счётчики трафика и PeerPath.
        tr.Check(client.BytesSent() == hello.size() && client.BytesRecv() == reply.size(),
            "Счётчики клиента BytesSent/BytesRecv точны");
        tr.Check(accepted.BytesRecv() == hello.size() && accepted.BytesSent() == reply.size(),
            "Счётчики принятого сокета BytesRecv/BytesSent точны");
        tr.Check(client.PeerPath() == sockPath,
            "client.PeerPath() вернул путь сервера (" + client.PeerPath() + ")");

        // 2.4. Закрытие принятого клиентского сокета НЕ должно удалять файл сервера!
        accepted.DoSend();
        char eofBuf[8] = {};
        tr.Check(client.Recv(eofBuf, sizeof(eofBuf)) == 0,
            "После accepted.DoSend() клиент получил EOF (0 байт)");
        accepted.Close();
        tr.Check(SocketFileExists(sockPath),
            "Закрытие принятого клиентского сокета не удалило файл сервера");

        // 2.5. Проверка SO_PEERCRED (Linux) или SOCK_EOPNOTSUPP (Windows).
        int      pid = 0;
        uint32_t uid = 0;
        uint32_t gid = 0;
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        tr.Check(!client.GetPeerCredentials(pid, uid, gid) && GET_NET_ERROR() == SOCK_EOPNOTSUPP,
            "Windows: GetPeerCredentials() вернул false и SOCK_EOPNOTSUPP");
#else
        const bool gotCreds = client.GetPeerCredentials(pid, uid, gid);
        tr.Check(gotCreds && pid > 0,
            "Linux: GetPeerCredentials() вернул PID=" + std::to_string(pid) +
            ", UID=" + std::to_string(uid) + ", GID=" + std::to_string(gid));
#endif

        tr.EndSuite();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///  3. SOCKETPAIR И ДАТАГРАММНЫЙ РЕЖИМ (SOCK_DGRAM, LINUX)             ///
    ///////////////////////////////////////////////////////////////////////////

    void TestPairAndDatagram(TestRunner& tr)
    {
        tr.BeginSuite("3. CreatePair (socketpair) и датаграммный режим (SOCK_DGRAM)");

        UnixSocket a;
        UnixSocket b;
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        tr.Check(!UnixSocket::CreatePair(a, b) && GET_NET_ERROR() == SOCK_EOPNOTSUPP,
            "Windows: CreatePair() вернул false и SOCK_EOPNOTSUPP");
        tr.Info("Тест SOCK_DGRAM пропущен на Windows (AF_UNIX поддерживает только SOCK_STREAM).");
#else
        // 3.1. CreatePair (SOCK_STREAM).
        if (tr.Check(UnixSocket::CreatePair(a, b, SOCK_STREAM) && a.IsCreated() && b.IsCreated(),
            "Linux: CreatePair(SOCK_STREAM) создал связанную пару сокетов"))
        {
            const std::string ping = "PAIR_PING";
            tr.Check(a.Send(ping) == static_cast<int>(ping.size()),
                "Отправка через первый конец socketpair успешна");
            char buf[32] = {};
            const int n = b.Recv(buf, sizeof(buf));
            tr.Check(n == static_cast<int>(ping.size()) && std::string(buf, static_cast<size_t>(n)) == ping,
                "Приём на втором конце socketpair совпал");
        }

        // 3.2. Датаграммный Unix-сокет (SOCK_DGRAM: SendTo / RecvFrom).
        const std::string srvPath = MakeTempSockPath("libother_unix_dgram_srv.sock");
        const std::string cliPath = MakeTempSockPath("libother_unix_dgram_cli.sock");

        UnixSocket dSrv(SOCK_DGRAM, true);
        UnixSocket dCli(SOCK_DGRAM, true);
        if (tr.Check(dSrv.IsCreated() && dCli.IsCreated() && dSrv.Bind(srvPath) && dCli.Bind(cliPath),
            "Linux: созданы и привязаны два SOCK_DGRAM Unix-сокета"))
        {
            dSrv.SetRecvTimeout(2000);
            dCli.SetRecvTimeout(2000);

            const std::string dMsg = "UNIX_DATAGRAM_PAYLOAD";
            tr.Check(dCli.SendTo(dMsg, srvPath) == static_cast<int>(dMsg.size()),
                "SendTo() отправил датаграмму на серверный путь");

            char        buf[64] = {};
            std::string fromPath;
            const int   n = dSrv.RecvFrom(buf, sizeof(buf), fromPath);
            tr.Check(n == static_cast<int>(dMsg.size()) && std::string(buf, static_cast<size_t>(n)) == dMsg,
                "RecvFrom() принял точную датаграмму");
            tr.Check(fromPath == cliPath,
                "RecvFrom() определил путь отправителя (" + fromPath + ")");
        }
#endif

        tr.EndSuite();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///  4. ОПЦИИ, НЕБЛОКИРУЮЩИЙ РЕЖИМ И НЕГАТИВНЫЕ ПРОВЕРКИ                ///
    ///////////////////////////////////////////////////////////////////////////

    void TestOptionsAndErrors(TestRunner& tr)
    {
        tr.BeginSuite("4. Опции сокета, неблокирующий режим и негативные проверки");

        // Закрытый сокет -> SOCK_EBADF.
        UnixSocket  closed;
        char        buf[16] = {};
        std::string from = "dirty";

        tr.Check(!closed.Bind("/tmp/should_fail.sock") && GET_NET_ERROR() == SOCK_EBADF,
            "Bind() на закрытом сокете -> false и SOCK_EBADF");
        tr.Check(!closed.Connect("/tmp/should_fail.sock") && GET_NET_ERROR() == SOCK_EBADF,
            "Connect() на закрытом сокете -> false и SOCK_EBADF");
        tr.Check(closed.Send("abc", 3) == -1 && GET_NET_ERROR() == SOCK_EBADF,
            "Send() на закрытом сокете -> -1 и SOCK_EBADF");
        tr.Check(closed.Recv(buf, sizeof(buf)) == -1 && GET_NET_ERROR() == SOCK_EBADF,
            "Recv() на закрытом сокете -> -1 и SOCK_EBADF");
        tr.Check(closed.SendTo("abc", 3, "/tmp/x.sock") == -1 && GET_NET_ERROR() == SOCK_EBADF,
            "SendTo() на закрытом сокете -> -1 и SOCK_EBADF");
        tr.Check(closed.RecvFrom(buf, sizeof(buf), from) == -1 &&
            GET_NET_ERROR() == SOCK_EBADF && from.empty(),
            "RecvFrom() на закрытом сокете -> -1, SOCK_EBADF и очистка outPath");

        // Проверка неверных путей (пустой и слишком длинный).
        UnixSocket open(SOCK_STREAM);
        tr.Check(open.IsCreated(), "Создан открытый SOCK_STREAM Unix-сокет");
        tr.Check(!open.Bind("") && GET_NET_ERROR() == SOCK_EINVAL,
            "Bind(\"\") отклонён с SOCK_EINVAL");
        tr.Check(!open.Connect("") && GET_NET_ERROR() == SOCK_EINVAL,
            "Connect(\"\") отклонён с SOCK_EINVAL");

        const std::string tooLong(UnixSocket::MaxPathLength() + 10, 'a');
        tr.Check(!open.Bind(tooLong) && GET_NET_ERROR() == SOCK_ENAMETOOLONG,
            "Bind(слишком длинный путь) отклонён с SOCK_ENAMETOOLONG");
        tr.Check(!open.Connect(tooLong) && GET_NET_ERROR() == SOCK_ENAMETOOLONG,
            "Connect(слишком длинный путь) отклонён с SOCK_ENAMETOOLONG");

        // Таймауты, буферы, неблокирующий режим.
        tr.Check(open.SetRecvTimeout(200) == 0 && open.GetRecvTimeout() >= 150,
            "SetRecvTimeout(200) / GetRecvTimeout() работают корректно");
        tr.Check(open.SetSendBufferSize(65536) == 0 && open.GetSendBufferSize() >= 65536,
            "SetSendBufferSize / GetSendBufferSize работают корректно");
        tr.Check(open.SetBlocking(false) && !open.IsBlocking(),
            "SetBlocking(false) / IsBlocking() == false");

        // Подключение к несуществующему сокету -> CreateClient вернёт пустой объект.
        UnixSocket missing = UnixSocket::CreateClient(MakeTempSockPath("libother_nonexistent_99999.sock"));
        tr.Check(!missing.IsCreated() && missing.IsClosed() && GET_NET_ERROR() != 0,
            "CreateClient() к несуществующему пути вернул закрытый сокет и ненулевой код ошибки");

        tr.EndSuite();
    }
} // anonymous namespace

#include "Utils.h"

int main()
{
    other::utils::InitConsoleUtf8();
    TestRunner tr;

    std::cout << "Запуск набора тестов UnixSocket...\n"
        << "Платформа: "
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        << "Windows (AF_UNIX / Winsock2)\n";
#else
        << "Linux (AF_UNIX / POSIX)\n";
#endif

    try
    {
        TestConstructorsMoveAndAutoUnlink(tr);
        TestStreamServerClient(tr);
        TestPairAndDatagram(tr);
        TestOptionsAndErrors(tr);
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
