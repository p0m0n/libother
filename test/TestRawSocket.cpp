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

#include <cstring>
#include <iostream>
#include <locale>
#include <string>
#include <vector>
#include "Utils.h"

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
                      << "  ИТОГОВЫЙ ОТЧЁТ ТЕСТИРОВАНИЯ RawSocket\n"
                      << "  Сценариев OK:    " << _suitesPassed << '\n'
                      << "  Сценариев FAIL:  " << _suitesFailed << '\n'
                      << "  Проверок PASS:   " << _totalPassed << '\n'
                      << "  Проверок FAIL:   " << _totalFailed << '\n'
                      << "########################################################################\n";

            return (_totalFailed == 0 && _suitesFailed == 0) ? 0 : 1;
        }
    };


    ///////////////////////////////////////////////////////////////////////////
    ///  1. КОНСТРУКТОРЫ, ПЕРЕМЕЩЕНИЕ (БЕЗ UB) И СОСТОЯНИЕ                  ///
    ///////////////////////////////////////////////////////////////////////////

    void TestConstructorsAndMove(TestRunner& tr)
    {
        tr.BeginSuite("1. Конструкторы, перемещение и состояние RawSocket");

        // Конструктор по умолчанию создаёт пустой закрытый сокет.
        RawSocket emptyRaw;
        tr.Check(!emptyRaw.IsCreated() && emptyRaw.IsClosed(),
                 "Конструктор по умолчанию: IsCreated() == false и IsClosed() == true");
        tr.Check(emptyRaw.AddressFamily() == 0 && emptyRaw.ProtocolType() == 0,
                 "Конструктор по умолчанию: AddressFamily() == 0 и ProtocolType() == 0");

        // Проверяем move-конструктор и move-присваивание (не должны портить память и закрывать stdin FD 0).
        RawSocket moved1(std::move(emptyRaw));
        RawSocket moved2;
        moved2 = std::move(moved1);
        tr.Check(moved2.IsClosed() && moved1.IsClosed() && emptyRaw.IsClosed(),
                 "Move-конструктор и move-присваивание на пустом RawSocket безопасны");

        // Проверяем передачу реального Socket через RawSocket(Socket&&) и const SockInternal().
        Socket udpSock(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (tr.Check(udpSock.IsCreated(), "Создан вспомогательный Socket для проверки владения RawSocket(Socket&&)"))
        {
            RawSocket wrapped(std::move(udpSock));
            tr.Check(!udpSock.IsCreated(),
                     "После RawSocket(std::move(sock)) исходный Socket стал пустым");
            tr.Check(wrapped.IsCreated() && wrapped.AddressFamily() == AF_INET,
                     "RawSocket принял владение сокетом и сохранил AddressFamily() == AF_INET");

            // Перемещаем активный RawSocket в новый объект.
            RawSocket movedActive(std::move(wrapped));
            const RawSocket& constRef = movedActive;
            tr.Check(!wrapped.IsCreated() && movedActive.IsCreated(),
                     "Move-конструктор корректно перенёс активный дескриптор");
            tr.Check(constRef.SockInternal().IsCreated(),
                     "const SockInternal() возвращает валидную константную ссылку");
            tr.Check(movedActive.Close() && movedActive.IsClosed(),
                     "Close() корректно закрыл сокет");
            tr.Check(movedActive.Dispose(),
                     "Dispose() на уже закрытом RawSocket безопасен и возвращает true");
        }

        tr.EndSuite();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///  2. ВАЛИДАЦИЯ АРГУМЕНТОВ И КОДЫ ОШИБОК НА ЗАКРЫТОМ СОКЕТЕ           ///
    ///////////////////////////////////////////////////////////////////////////

    void TestValidationAndClosedErrors(TestRunner& tr)
    {
        tr.BeginSuite("2. Валидация аргументов и коды ошибок на закрытом RawSocket");

        RawSocket closed;
        std::string senderIp = "stale_value";
        std::vector<uint8_t> buf(64, 0);
        const uint8_t sample[4] = {1, 2, 3, 4};

        // Операции на закрытом сокете обязаны выставлять SOCK_EBADF.
        tr.Check(!closed.SetHeaderIncluded(true) && GET_NET_ERROR() == SOCK_EBADF,
                 "SetHeaderIncluded() на закрытом сокете -> false + SOCK_EBADF");
        tr.Check(!closed.IsHeaderIncluded() && GET_NET_ERROR() == SOCK_EBADF,
                 "IsHeaderIncluded() на закрытом сокете -> false + SOCK_EBADF");
        tr.Check(!closed.SetReceiveAll(true) && GET_NET_ERROR() == SOCK_EBADF,
                 "SetReceiveAll() на закрытом сокете -> false + SOCK_EBADF");
        tr.Check(!closed.SetBindToDevice("lo") && GET_NET_ERROR() == SOCK_EBADF,
                 "SetBindToDevice() на закрытом сокете -> false + SOCK_EBADF");
        tr.Check(closed.SendTo(sample, sizeof(sample), "127.0.0.1") == -1 && GET_NET_ERROR() == SOCK_EBADF,
                 "SendTo() на закрытом сокете -> -1 + SOCK_EBADF");

        // RecvFrom() на закрытом сокете обязан очистить senderIp и выставить SOCK_EBADF.
        tr.Check(closed.RecvFrom(buf, senderIp) == -1 && GET_NET_ERROR() == SOCK_EBADF && senderIp.empty(),
                 "RecvFrom() на закрытом сокете -> -1 + SOCK_EBADF + очистка senderIp");

        tr.Check(!closed.PollRead(0) && !closed.PollWrite(0),
                 "PollRead(0) и PollWrite(0) на закрытом сокете -> false");

        // Проверяем валидацию аргументов на открытом сокете (AF_INET).
        Socket rawHelper(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        RawSocket openSock(std::move(rawHelper));
        if (tr.Check(openSock.IsCreated(), "Создан открытый сокет для проверки валидации аргументов"))
        {
            tr.Check(openSock.SendTo(nullptr, 10, "127.0.0.1") == -1 && GET_NET_ERROR() == SOCK_EINVAL,
                     "SendTo(nullptr, 10, ...) -> -1 + SOCK_EINVAL");
            tr.Check(openSock.SendTo(sample, 4, "not_an_ip") == -1 && GET_NET_ERROR() == SOCK_EINVAL,
                     "SendTo() с невалидным IP -> -1 + SOCK_EINVAL");
            tr.Check(openSock.SendTo(sample, 4, "127.0.0.1", -1) == -1 && GET_NET_ERROR() == SOCK_EINVAL,
                     "SendTo() с портом -1 -> -1 + SOCK_EINVAL");
            tr.Check(openSock.SendTo(sample, 4, "127.0.0.1", 70000) == -1 && GET_NET_ERROR() == SOCK_EINVAL,
                     "SendTo() с портом 70000 -> -1 + SOCK_EINVAL");
            tr.Check(openSock.SendTo(sample, 4, "::1") == -1 && GET_NET_ERROR() == SOCK_EAFNOSUPPORT,
                     "SendTo() с IPv6-адресом на AF_INET-сокете -> -1 + SOCK_EAFNOSUPPORT");

            std::vector<uint8_t> emptyVec;
            senderIp = "old_ip";
            tr.Check(openSock.RecvFrom(emptyVec, senderIp) == -1 && GET_NET_ERROR() == SOCK_EINVAL && senderIp.empty(),
                     "RecvFrom(пустой вектор) -> -1 + SOCK_EINVAL + очистка senderIp");
            tr.Check(openSock.RecvFrom(nullptr, 16, senderIp) == -1 && GET_NET_ERROR() == SOCK_EINVAL,
                     "RecvFrom(nullptr, 16) -> -1 + SOCK_EINVAL");
            tr.Check(!openSock.SetBindToDevice("") && GET_NET_ERROR() == SOCK_EINVAL,
                     "SetBindToDevice(\"\") -> false + SOCK_EINVAL");

            // Проверяем SetTtl / GetTtl и таймауты.
            tr.Check(openSock.SetTtl(64) && openSock.GetTtl() == 64,
                     "SetTtl(64) и GetTtl() работают корректно");
            tr.Check(openSock.SetRecvTimeout(500) == 0 && openSock.SetSendTimeout(500) == 0,
                     "SetRecvTimeout(500) и SetSendTimeout(500) вернули 0");
        }

        tr.EndSuite();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///  3. КОНТРОЛЬНАЯ СУММА RFC 1071 (CHECKSUM / VERIFY)                  ///
    ///////////////////////////////////////////////////////////////////////////

    void TestChecksumRFC1071(TestRunner& tr)
    {
        tr.BeginSuite("3. Контрольная сумма RFC 1071 (CalculateChecksum / VerifyChecksum)");

        // Классический тестовый вектор из RFC 1071 (Section 3): 00 01 f2 03 f4 f5 f6 f7 -> сумма 0xDDF2 -> ~ = 0x220D.
        const uint8_t rfcVector[8] = {0x00, 0x01, 0xF2, 0x03, 0xF4, 0xF5, 0xF6, 0xF7};
        const uint16_t rfcCs = RawSocket::CalculateChecksum(rfcVector, sizeof(rfcVector));
        tr.Check(rfcCs == 0x220D,
                 "RFC 1071 эталонный вектор (00 01 f2 03 f4 f5 f6 f7) дал 0x220D");

        // Формируем ICMP Echo Request (нечётная длина 9 байт для проверки padding последнего байта).
        std::vector<uint8_t> icmp = {
            0x08, 0x00,       // Type = 8 (Echo Request), Code = 0
            0x00, 0x00,       // Checksum (временно 0)
            0x12, 0x34,       // Identifier
            0x00, 0x01,       // Sequence Number
            0xAB              // 1 байт полезной нагрузки (нечётная длина)
        };
        const uint16_t cs = RawSocket::CalculateChecksum(icmp.data(), icmp.size());
        // Записываем контрольную сумму в сетевом порядке байтов (big-endian).
        icmp[2] = static_cast<uint8_t>((cs >> 8U) & 0xFFU);
        icmp[3] = static_cast<uint8_t>(cs & 0xFFU);

        tr.Check(RawSocket::VerifyChecksum(icmp.data(), icmp.size()),
                 "VerifyChecksum() подтвердил корректность ICMP-пакета нечётной длины");

        // Портим 1 бит в полезной нагрузке — проверка обязана вернуть false.
        icmp.back() ^= 0x01U;
        tr.Check(!RawSocket::VerifyChecksum(icmp.data(), icmp.size()),
                 "VerifyChecksum() обнаружил искажение одного бита в пакете");

        // Проверяем граничные случаи (nullptr / 0).
        tr.Check(RawSocket::CalculateChecksum(nullptr, 10) == 0 && RawSocket::CalculateChecksum(rfcVector, 0) == 0,
                 "CalculateChecksum(nullptr / 0) возвращает 0");
        tr.Check(!RawSocket::VerifyChecksum(nullptr, 10) && !RawSocket::VerifyChecksum(rfcVector, 0),
                 "VerifyChecksum(nullptr / 0) возвращает false");

        tr.EndSuite();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///  4. РАЗБОР ДЛИНЫ ЗАГОЛОВКА IPv4 (GETIPV4HEADERLENGTH)               ///
    ///////////////////////////////////////////////////////////////////////////

    void TestIPv4HeaderLength(TestRunner& tr)
    {
        tr.BeginSuite("4. Валидация и извлечение длины IPv4-заголовка (GetIPv4HeaderLength)");

        // Стандартный IPv4-заголовок (version=4, IHL=5 -> 20 байт).
        std::vector<uint8_t> ipv4Std(28, 0);
        ipv4Std[0] = 0x45;
        tr.Check(RawSocket::GetIPv4HeaderLength(ipv4Std.data(), ipv4Std.size()) == 20,
                 "IPv4 с IHL=5 -> 20 байт");

        // IPv4-заголовок с опциями (version=4, IHL=6 -> 24 байта).
        std::vector<uint8_t> ipv4Opt(32, 0);
        ipv4Opt[0] = 0x46;
        tr.Check(RawSocket::GetIPv4HeaderLength(ipv4Opt.data(), ipv4Opt.size()) == 24,
                 "IPv4 с IHL=6 -> 24 байта");

        // Усечённый пакет (< 20 байт) -> 0.
        tr.Check(RawSocket::GetIPv4HeaderLength(ipv4Std.data(), 19) == 0,
                 "Усечённый пакет (19 байт) -> 0");

        // Неверная версия (IPv6: 0x60) -> 0.
        std::vector<uint8_t> ipv6Pkt(40, 0);
        ipv6Pkt[0] = 0x60;
        tr.Check(RawSocket::GetIPv4HeaderLength(ipv6Pkt.data(), ipv6Pkt.size()) == 0,
                 "Пакет IPv6 (version=6) -> 0");

        // Некорректный IHL < 5 (0x44 -> 16 байт) -> 0.
        std::vector<uint8_t> badIhl(24, 0);
        badIhl[0] = 0x44;
        tr.Check(RawSocket::GetIPv4HeaderLength(badIhl.data(), badIhl.size()) == 0,
                 "Некорректный IHL=4 (< 20 байт) -> 0");

        // IHL больше фактического размера пакета (IHL=10 -> 40 байт при размере 24) -> 0.
        badIhl[0] = 0x4A;
        tr.Check(RawSocket::GetIPv4HeaderLength(badIhl.data(), badIhl.size()) == 0,
                 "IHL больше длины буфера -> 0");

        tr.EndSuite();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///  5. РЕАЛЬНЫЙ ОБМЕН SENDTO / RECVFROM (UDP LOOPBACK БЕЗ ROOT)        ///
    ///////////////////////////////////////////////////////////////////////////

    void TestSendToRecvFromLoopback(TestRunner& tr)
    {
        tr.BeginSuite("5. SendTo / RecvFrom (обмен на 127.0.0.1 и проверка senderIp)");

        // Используем RawSocket(Socket&&) с UDP-сокетами для проверки логики SendTo/RecvFrom без прав root.
        Socket rawRx(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        Socket rawTx(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (!tr.Check(rawRx.IsCreated() && rawTx.IsCreated(), "Создана пара сокетов для проверки SendTo/RecvFrom"))
        {
            tr.EndSuite();
            return;
        }

        RawSocket receiver(std::move(rawRx));
        RawSocket sender(std::move(rawTx));

        tr.Check(receiver.Bind("127.0.0.1", 0), "Привязка приёмника на 127.0.0.1:0");
        const int port = receiver.SockInternal().LocalPort();
        receiver.SetRecvTimeout(1000);

        const std::vector<uint8_t> msg = {'P', 'I', 'N', 'G', 0x01, 0x02};
        const int sent = sender.SendTo(msg, "127.0.0.1", port);
        tr.Check(sent == static_cast<int>(msg.size()),
                 "SendTo(vector) отправил ровно 6 байтов на 127.0.0.1");

        tr.Check(receiver.PollRead(500),
                 "PollRead(500) зафиксировал пришедший пакет");

        std::vector<uint8_t> recvBuf(64, 0);
        std::string senderIp;
        const int received = receiver.RecvFrom(recvBuf, senderIp);
        tr.Check(received == static_cast<int>(msg.size()),
                 "RecvFrom(vector) принял ровно 6 байтов");
        tr.Check(senderIp == "127.0.0.1",
                 "RecvFrom() корректно определил senderIp == \"127.0.0.1\"");
        tr.Check(std::memcmp(recvBuf.data(), msg.data(), msg.size()) == 0,
                 "Принятые байты побайтово совпадают с отправленными");

        tr.EndSuite();
    }


    ///////////////////////////////////////////////////////////////////////////
    ///  6. ПРИВИЛЕГИРОВАННЫЙ ТЕСТ SOCK_RAW ICMP PING (ROOT / ADMIN)        ///
    ///////////////////////////////////////////////////////////////////////////

    void TestPrivilegedRawICMP(TestRunner& tr)
    {
        tr.BeginSuite("6. Привилегированный SOCK_RAW ICMP Echo на 127.0.0.1 (root / Admin)");

        RawSocket icmpSock(IPPROTO_ICMP, AF_INET);
        if (!icmpSock.IsCreated())
        {
            const int err = GET_NET_ERROR();
            if (err == SOCK_EACCES || err == SOCK_EPERM)
            {
                tr.Info("Тест SOCK_RAW пропущен: запуск без прав root / Administrator (ожидаемое поведение ОС).");
                tr.Check(true, "Отказ ОС без прав администратора корректно сохранил SOCK_EACCES / SOCK_EPERM");
                tr.EndSuite();
                return;
            }
            tr.Check(false, "Неожиданная ошибка создания RawSocket(IPPROTO_ICMP, AF_INET)", err);
            tr.EndSuite();
            return;
        }

        // При наличии прав проверяем IP_HDRINCL (включение и выключение обратно для ICMP).
        tr.Check(icmpSock.SetHeaderIncluded(true) && icmpSock.IsHeaderIncluded(),
                 "SetHeaderIncluded(true) и IsHeaderIncluded() == true на IPv4 SOCK_RAW");
        tr.Check(icmpSock.SetHeaderIncluded(false) && !icmpSock.IsHeaderIncluded(),
                 "SetHeaderIncluded(false) и IsHeaderIncluded() == false");

        icmpSock.SetRecvTimeout(1000);

        // Собираем валидный ICMP Echo Request.
        std::vector<uint8_t> echoReq = {
            0x08, 0x00,             // Type = 8 (Echo Request), Code = 0
            0x00, 0x00,             // Checksum
            0x42, 0x42,             // Identifier
            0x00, 0x01,             // Sequence
            'o',  't',  'h',  'e',  'r' // Payload
        };
        const uint16_t cs = RawSocket::CalculateChecksum(echoReq.data(), echoReq.size());
        echoReq[2] = static_cast<uint8_t>((cs >> 8U) & 0xFFU);
        echoReq[3] = static_cast<uint8_t>(cs & 0xFFU);

        tr.Check(icmpSock.SendTo(echoReq, "127.0.0.1") == static_cast<int>(echoReq.size()),
                 "Отправлен ICMP Echo Request на 127.0.0.1");

        // Читаем ответ (на loopback может сначала вернуться собственный Echo Request, затем Echo Reply).
        bool gotReply = false;
        std::vector<uint8_t> rxBuf(1024, 0);
        for (int attempt = 0; attempt < 5 && icmpSock.PollRead(500); ++attempt)
        {
            std::string fromIp;
            const int n = icmpSock.RecvFrom(rxBuf, fromIp);
            if (n <= 0)
                break;

            const size_t ipHdrLen = RawSocket::GetIPv4HeaderLength(rxBuf.data(), static_cast<size_t>(n));
            if (ipHdrLen > 0 && static_cast<size_t>(n) >= ipHdrLen + 8)
            {
                const uint8_t* icmpData = rxBuf.data() + ipHdrLen;
                const size_t icmpLen    = static_cast<size_t>(n) - ipHdrLen;
                // Type == 0 (Echo Reply), Identifier == 0x4242.
                if (icmpData[0] == 0x00 && icmpData[4] == 0x42 && icmpData[5] == 0x42)
                {
                    gotReply = RawSocket::VerifyChecksum(icmpData, icmpLen) && (fromIp == "127.0.0.1");
                    break;
                }
            }
        }
        tr.Check(gotReply, "Получен валидный ICMP Echo Reply от 127.0.0.1 с корректной контрольной суммой");

        tr.EndSuite();
    }
} // anonymous namespace


int main()
{
    other::utils::InitConsoleUtf8();
    TestRunner tr;

    std::cout << "Запуск набора тестов RawSocket...\n"
              << "Платформа: "
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
              << "Windows (Winsock2)\n";
#else
              << "Linux (POSIX)\n";
#endif

    try
    {
        TestConstructorsAndMove(tr);
        TestValidationAndClosedErrors(tr);
        TestChecksumRFC1071(tr);
        TestIPv4HeaderLength(tr);
        TestSendToRecvFromLoopback(tr);
        TestPrivilegedRawICMP(tr);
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

    std::cout << tr.PrintSummary();
    system("pause");
    return 0;
}