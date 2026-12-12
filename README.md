# libother
Кроссплатформенная утилитарная и сетевая библиотека на **C++20** для **Windows (Winsock2 / MSVC)** и **Linux (POSIX / GCC)**.

- Без внешних зависимостей — только стандартная библиотека C++20 и системные API ОС.
- Сетевые классы используют модель владения RAII (`move-only`) и не выбрасывают исключений при сетевых сбоях (точные коды ошибок ОС сохраняются в `GET_NET_ERROR()`).

## Состав библиотеки
**Время: (`other::time`):**
   - `TimeSpan` — представляет интервал времени (длительность), измеренный в тактах (`100 нс`).
   - `DateTime` — представляет момент времени, выраженный в виде даты и времени суток, с парсингом, форматированием и арифметикой.

**Таймеры: (`other::time::timer`)**
   - `Timer` — базовый класс управления логикой таймеров.
   - `ThreadTimer` — потокобезопасный контроллер для управления таймерами.
   - `IntervalTimer` — класс для отсчёта повторяющихся временных интервалов.

**Сеть (`other::net::sockets`):**
   - `Socket`         — кроссплатформенная базовая обёртка системного сокета (TCP/UDP, IPv4/IPv6 Dual-Stack, таймауты, буферы, QoS, Broadcast/Multicast, опрос готовности).
   - `TCPClient`      — TCP-клиент с подключением по таймауту, `Reconnect()`, работой через `SocketStream` и пакетным обменом `ByteBuffer`.
   - `TCPServer`      — событийный TCP-сервер поверх `SocketSelector` с лимитами клиентов, очередями отправки и статистикой подключений.
   - `UDPSocket`      — обёртка UDP-сокета (`SOCK_DGRAM`) с поддержкой датаграммного и соединённого режимов, IPv4/IPv6 (Dual-Stack), Broadcast, Multicast и `PKTINFO`.
   - `RawSocket`      — обёртка сырого сокета (`SOCK_RAW`) для работы на сетевом уровне (IPv4/IPv6, ICMP, кастомные пакеты, контрольные суммы RFC 1071).
   - `SocketSelector` — инструмент мультиплексирования (`epoll` на Linux, `WSAPoll` на Windows) для синхронного мониторинга группы сокетов.
   - `SocketStream`   — буферизованный потоковый адаптер для чтения/записи строк, примитивов и пакетов поверх `Socket`.
   - `ByteBuffer`     — динамический буфер для бинарной сериализации и десериализации сетевых пакетов.
   - `SSLSocket`      — зарезервированный класс для TLS/SSL-соединений *(в разработке)*.
   - `UnixSocket`     — кроссплатформенная обёртка локального сокета домена Unix (`AF_UNIX`, Windows 10/11 и Linux) для быстрого IPC с автоудалением файла сокета, `socketpair` и `SO_PEERCRED` на Linux.

**Кодирование (`other::crypt::base`):**
   - `Base` — набор алгоритмов кодирования и декодирования бинарных данных (Base16, Base26, Base32 / Hex / Crockford, Base36, Base45, Base58 Bitcoin / Flickr / Ripple, Base62, Base64 / URL, Base85 Math / Z85 / ASCII85 / PDF) и PEM-макросы.

## Структура репозитория
   - `include/` — публичные заголовочные файлы (`include/net/sockets/` — сетевой стек, `include/hpp/` — шаблонные типы).
   - `src/`     — реализация модулей и внутренние заголовки (`src/private/`).
   - `test/`    — модульные тесты и примеры (`TestSocket.cpp`, `TestUDPSocket.cpp`, `TestRawSocket.cpp`, `TestTCPServer.cpp` и др.).

## Требования и подключение
   - Компилятор с поддержкой **C++20** (MSVC 2019+ на Windows, GCC / Clang на Linux).
   - **Windows:** подключить пути `include/`, `include/net/sockets/`, `src/` и библиотеку `ws2_32.lib` (рекомендуется флаг `/utf-8`).
   - **Linux:** добавить `-std=c++20 -pthread` и пути `-Iinclude -Iinclude/net/sockets -Isrc`.
   
Пример сборки теста на Linux:

```bash
g++ -std=c++20 -pthread -Iinclude -Iinclude/net/sockets -Isrc \
  test/TestUDPSocket.cpp src/net/sockets/UDPSocket.cpp src/net/sockets/Socket.cpp \
  src/DateTime.cpp src/TimeSpan.cpp -o test_udp && ./test_udp
```

## Лицензия
Проект распространяется под лицензией **GNU General Public License v3.0** — подробности в файле [LICENSE](https://www.google.com/search?q=LICENSE).
