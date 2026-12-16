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

#ifndef LIBOTHER_NET_UNIX_SOCKET_H
#define LIBOTHER_NET_UNIX_SOCKET_H


#include "Socket.h"


namespace other::net::sockets
{
    /**
     * @class UnixSocket
     * @brief Кроссплатформенная RAII-обёртка над локальным сокетом домена Unix (`AF_UNIX`) для быстрого IPC.
     *
     * Обеспечивает межпроцессное взаимодействие (IPC) на одном хосте в обход сетевого стека TCP/IP
     * с адресацией через путь к файлу сокета в файловой системе. Работает на **Linux (POSIX `<sys/un.h>`)**
     * и **Windows 10 (1803+) / Windows 11 (`<afunix.h>`)**.
     *
     * **Поддерживаемые режимы:**
     * - **Потоковый (`SOCK_STREAM`)** — поддерживается на Windows и Linux (`Bind`, `Listen`, `Accept`, `Connect`, `Send`, `Recv`).
     * - **Датаграммный (`SOCK_DGRAM`)** — поддерживается на Linux (`Bind`, `SendTo`, `RecvFrom`, `CreatePair`);
     *   на Windows ОС возвращает `SOCK_EPROTONOSUPPORT`.
     *
     * **Владение и автоматическая очистка файла сокета:**
     * Эксклюзивно владеет базовым `Socket` (`move-only`, копирование запрещено). Если сокет был привязан
     * через `Bind()` с активным `autoUnlink == true` (по умолчанию), файл сокета автоматически удаляется
     * с диска при вызове `Close()`, `Dispose()` или в деструкторе. Клиентские сокеты из `Accept()`
     * никогда не удаляют файл сервера.
     *
     * **Обработка ошибок и потокобезопасность:**
     * Сетевые сбои не выбрасывают исключений: методы возвращают `-1`, `false` или пустой объект,
     * а точный код ошибки ОС сохраняется в `GET_NET_ERROR()`. Исключение `std::bad_alloc` возможно
     * только при выделении памяти под `std::string`. Синхронизацию при доступе из разных потоков
     * обеспечивает вызывающий код.
     */
    class UnixSocket
    {
    private:
        Socket      _socket;             ///< Базовый системный сокет ОС (`AF_UNIX`) под управлением RAII.
        std::string _boundPath;          ///< Путь к файлу сокета, привязанному этим экземпляром (для автоудаления).
        bool        _autoUnlink = true;  ///< Удалять ли файл `_boundPath` при закрытии или уничтожении сокета.

        /**
         * @brief Удаляет файл `_boundPath` (если `_autoUnlink == true`) и очищает `_boundPath`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        void CleanupBoundPath() noexcept;

    public:
        ///////////////////////////////////////////////////////////////////////
        ///            КОНСТРУКТОРЫ, ФАБРИКИ, ПЕРЕМЕЩЕНИЕ И ДЕСТРУКТОР      ///
        ///////////////////////////////////////////////////////////////////////
        /**
         * @brief Создаёт пустой (неоткрытый) экземпляр `UnixSocket` без системных вызовов.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        UnixSocket() noexcept = default;
        /**
         * @brief Создаёт новый системный сокет домена Unix (`AF_UNIX`) указанного типа.
         * @param [in] type       Тип сокета: `SOCK_STREAM` (Windows и Linux) или `SOCK_DGRAM` (только Linux).
         * @param [in] autoUnlink Если `true`, файл сокета после `Bind()` будет удалён автоматически при закрытии.
         * @note При ошибке ОС `IsCreated()` вернёт `false`, а код ошибки сохранится в `GET_NET_ERROR()`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        explicit UnixSocket(int type, bool autoUnlink = true) noexcept;
        /**
         * @brief Принимает под управление уже созданный объект `Socket` через перемещение (без автоудаления файла).
         * @param [in,out] socket Перемещаемый базовый `Socket`; после вызова исходный объект становится пустым.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        explicit UnixSocket(Socket&& socket) noexcept;
        /**
         * @brief Деструктор: закрывает сокет и при включённом `autoUnlink` удаляет привязанный файл сокета.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        ~UnixSocket() noexcept;

        // Копирование запрещено: одним системным дескриптором может владеть только один объект (RAII).
        UnixSocket(const UnixSocket&) = delete;
        UnixSocket& operator=(const UnixSocket&) = delete;
        /**
         * @brief Конструктор перемещения: переносит владение сокетом и путём автоудаления из `other`.
         * @param [in,out] other Исходный объект `UnixSocket`; после перемещения становится закрытым и пустым.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        UnixSocket(UnixSocket&& other) noexcept;
        /**
         * @brief Оператор перемещающего присваивания: закрывает текущий сокет (с очисткой файла) и забирает `other`.
         * @param [in,out] other Исходный объект `UnixSocket`; после перемещения становится закрытым и пустым.
         * @return Ссылка на текущий объект (`*this`).
         * @note Безопасен при самоприсваивании. Гарантированно не выбрасывает исключений (`noexcept`).
         */
        UnixSocket& operator=(UnixSocket&& other) noexcept;

        /**
         * @brief Создаёт, привязывает и переводит в режим прослушивания потоковый (`SOCK_STREAM`) Unix-сервер.
         * @param [in] path           Путь к файлу сокета (длиной от 1 до `MaxPathLength()` байтов).
         * @param [in] backlog        Максимальная длина очереди входящих подключений (по умолчанию `SOMAXCONN`).
         * @param [in] removeExisting Если `true`, предварительно удаляет оставшийся старый файл сокета перед `Bind()`.
         * @param [in] autoUnlink     Если `true`, удалит файл сокета при закрытии или уничтожении сервера.
         * @return Готовый слушающий `UnixSocket` при успехе; пустой закрытый `UnixSocket` при ошибке (код в `GET_NET_ERROR()`).
         * @throws std::bad_alloc При нехватке памяти для копирования пути `path`.
         */
        static UnixSocket CreateServer(const std::string& path, int backlog = SOMAXCONN, bool removeExisting = true, bool autoUnlink = true);
        /**
         * @brief Создаёт потоковый (`SOCK_STREAM`) Unix-клиент и сразу подключает его к серверу по пути `path`.
         * @param [in] path Путь к файлу сокета работающего сервера.
         * @return Подключённый `UnixSocket` при успехе; пустой закрытый `UnixSocket` при ошибке (код в `GET_NET_ERROR()`).
         * @note Исключения не выбрасывает.
         */
        static UnixSocket CreateClient(const std::string& path) noexcept;
        /**
         * @brief Создаёт пару связанных безымянных Unix-сокетов (`::socketpair`) для локального IPC в памяти.
         * @param [out] first  Принимает первый конец связанной пары сокетов.
         * @param [out] second Принимает второй конец связанной пары сокетов.
         * @param [in]  type   Тип сокетов (`SOCK_STREAM` по умолчанию или `SOCK_DGRAM`).
         * @return `true` при успехе на Linux; на Windows всегда возвращает `false` и выставляет `SOCK_EOPNOTSUPP`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        static bool CreatePair(UnixSocket& first, UnixSocket& second, int type = SOCK_STREAM) noexcept;


        ///////////////////////////////////////////////////////////////////////
        ///            СОСТОЯНИЕ И УПРАВЛЕНИЕ ЖИЗНЕННЫМ ЦИКЛОМ              ///
        ///////////////////////////////////////////////////////////////////////
        /**
         * @brief Предоставляет неконстантный доступ к внутреннему объекту `Socket`.
         * @warning Прямое вмешательство в базовый сокет может нарушить состояние `UnixSocket`.
         * @return Ссылка на внутренний объект `Socket`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        Socket& SockInternal() noexcept;
        /**
         * @brief Предоставляет константный доступ к внутреннему объекту `Socket`.
         * @return Константная ссылка на внутренний объект `Socket`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        const Socket& SockInternal() const noexcept;
        /**
         * @brief Проверяет, создан ли и открыт ли системный дескриптор сокета.
         * @return `true`, если сокет открыт; иначе `false`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool IsCreated() const noexcept;
        /**
         * @brief Проверяет, закрыт ли сокет (или ещё не создавался).
         * @return `true`, если сокет закрыт; `false`, если открыт.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool IsClosed() const noexcept;
        /**
         * @brief Возвращает тип открытого сокета (`SOCK_STREAM`, `SOCK_DGRAM` или `0`, если сокет закрыт).
         * @return Числовой код типа сокета.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int SocketType() const noexcept;
        /**
         * @brief Возвращает суммарное число байтов, отправленных через этот сокет.
         * @return Количество отправленных байтов.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        uint64_t BytesSent() const noexcept;
        /**
         * @brief Возвращает суммарное число байтов, принятых через этот сокет.
         * @return Количество принятых байтов.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        uint64_t BytesRecv() const noexcept;
        /**
         * @brief Закрывает сокет и при включённом `autoUnlink` удаляет привязанный файл сокета с диска.
         * @return `true` при успешном закрытии; `false`, если сокет уже закрыт (`SOCK_EBADF`) или произошла ошибка ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool Close() noexcept;
        /**
         * @brief Закрывает сокет, удаляет привязанный файл (если `autoUnlink == true`) и сбрасывает все поля/счётчики.
         * @return `true`, если сокет закрыт (или уже был закрыт); `false` при ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool Dispose() noexcept;
        /**
         * @brief Запрещает дальнейший приём данных (`shutdown` канала чтения: `SD_RECEIVE` / `SHUT_RD`).
         * @note При ошибке сохраняет код ОС в `GET_NET_ERROR()`. Исключения не выбрасывает.
         */
        void DoRecv();
        /**
         * @brief Запрещает дальнейшую отправку данных, посылая EOF (`SD_SEND` / `SHUT_WR`).
         * @note При ошибке сохраняет код ОС в `GET_NET_ERROR()`. Исключения не выбрасывает.
         */
        void DoSend();
        /**
         * @brief Запрещает и приём, и отправку данных (`SD_BOTH` / `SHUT_RDWR`).
         * @note При ошибке сохраняет код ОС в `GET_NET_ERROR()`. Исключения не выбрасывает.
         */
        void DoBoth();


        ///////////////////////////////////////////////////////////////////////
        ///            ПРИВЯЗКА, ПРОСЛУШИВАНИЕ И ПОДКЛЮЧЕНИЕ                ///
        ///////////////////////////////////////////////////////////////////////
        /**
         * @brief Привязывает Unix-сокет к пути в файловой системе.
         * @param [in] path           Путь к файлу сокета (от 1 до `MaxPathLength()` байтов).
         * @param [in] removeExisting Если `true`, перед привязкой удаляет существующий файл по пути `path`.
         * @return `true` при успешной привязке; `false` при закрытом сокете (`SOCK_EBADF`), пустом пути (`SOCK_EINVAL`),
         *         слишком длинном пути (`SOCK_ENAMETOOLONG`) или ошибке `::bind()`.
         * @throws std::bad_alloc При нехватке памяти для сохранения `_boundPath`.
         */
        bool Bind(const std::string& path, bool removeExisting = true);
        /**
         * @brief Переводит привязанный потоковый (`SOCK_STREAM`) Unix-сокет в режим прослушивания.
         * @param [in] backlog Максимальная длина очереди ожидающих клиентов (`>= 0`, по умолчанию `SOMAXCONN`).
         * @return `true` при успехе; `false` при `backlog < 0` (`SOCK_EINVAL`), закрытом сокете или ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool Listen(int backlog = SOMAXCONN) noexcept;
        /**
         * @brief Принимает следующее входящее подключение и возвращает новый клиентский `UnixSocket`.
         * @return Валидный клиентский `UnixSocket` (с отключённым `autoUnlink`) при успехе;
         *         пустой закрытый `UnixSocket` при ошибке или `SOCK_EWOULDBLOCK` в неблокирующем режиме.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        UnixSocket Accept() noexcept;
        /**
         * @brief Подключает Unix-сокет к серверу по указанному пути файла сокета.
         * @param [in] path Путь к файлу сокета сервера (от 1 до `MaxPathLength()` байтов).
         * @return `true` при успешном подключении; `false` при закрытом сокете (`SOCK_EBADF`), неверном пути
         *         (`SOCK_EINVAL` / `SOCK_ENAMETOOLONG`) или ошибке `::connect()`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool Connect(const std::string& path) noexcept;


        ///////////////////////////////////////////////////////////////////////
        ///            ПОТОКОВЫЙ ОБМЕН ДАННЫМИ (SOCK_STREAM)                ///
        ///////////////////////////////////////////////////////////////////////
        /**
         * @brief Отправляет до `size` байтов через подключённый Unix-сокет за один системный вызов.
         * @param [in] data  Указатель на буфер данных (не может быть `nullptr`).
         * @param [in] size  Количество байтов для отправки (строго `> 0`).
         * @param [in] flags Дополнительные флаги системного `::send()` (по умолчанию `0`).
         * @return Число отправленных байтов (`> 0`); `0` при `SOCK_EWOULDBLOCK`; `-1` при ошибке (код в `GET_NET_ERROR()`).
         * @note Увеличивает счётчик `BytesSent()`. Исключения не выбрасывает.
         */
        int Send(const char* data, int size, int flags = 0);
        /**
         * @brief Отправляет байтовый вектор через подключённый Unix-сокет.
         * @param [in] data  Вектор байтов для отправки (пустой вектор возвращает `0` без отправки).
         * @param [in] flags Дополнительные флаги системного `::send()` (по умолчанию `0`).
         * @return Число отправленных байтов (`>= 0`); `-1` при ошибке или превышении `INT_MAX` (`SOCK_EINVAL`).
         * @note Исключения не выбрасывает.
         */
        int Send(const std::vector<uint8_t>& data, int flags = 0);
        /**
         * @brief Отправляет строку через подключённый Unix-сокет.
         * @param [in] data  Строка для отправки (пустая строка возвращает `0` без отправки).
         * @param [in] flags Дополнительные флаги системного `::send()` (по умолчанию `0`).
         * @return Число отправленных байтов (`>= 0`); `-1` при ошибке или превышении `INT_MAX` (`SOCK_EINVAL`).
         * @note Исключения не выбрасывает.
         */
        int Send(const std::string& data, int flags = 0);
        /**
         * @brief Гарантированно отправляет ровно `size` байтов в цикле (досылает остаток и повторяет при `EINTR`).
         * @param [in] data  Указатель на буфер данных (не может быть `nullptr`).
         * @param [in] size  Точное количество байтов для отправки (строго `> 0`).
         * @param [in] flags Дополнительные флаги `::send()` (по умолчанию `0`).
         * @return `true`, если отправлены все `size` байтов; `false` при ошибке или `SOCK_EWOULDBLOCK`.
         * @note Исключения не выбрасывает.
         */
        bool SendAll(const char* data, int size, int flags = 0);
        /**
         * @brief Принимает до `size` байтов из подключённого Unix-сокета за один системный вызов.
         * @param [out] data  Буфер для записи принятых байтов (не может быть `nullptr`).
         * @param [in]  size  Максимальный размер буфера в байтах (строго `> 0`).
         * @param [in]  flags Дополнительные флаги `::recv()` (по умолчанию `0`).
         * @return Число принятых байтов (`> 0`); `0` при штатном закрытии (EOF); `-1` при ошибке / `SOCK_EWOULDBLOCK`.
         * @note Увеличивает счётчик `BytesRecv()`. Исключения не выбрасывает.
         */
        int Recv(char* data, int size, int flags = 0);
        /**
         * @brief Гарантированно вычитывает ровно `size` байтов в цикле.
         * @param [out] data  Буфер размером не менее `size` байтов (не может быть `nullptr`).
         * @param [in]  size  Точное число байтов для чтения (строго `> 0`).
         * @param [in]  flags Дополнительные флаги `::recv()` (по умолчанию `0`).
         * @return `true`, если получены все `size` байтов; `false` при обрыве, таймауте или ошибке.
         * @note Исключения не выбрасывает.
         */
        bool RecvAll(char* data, int size, int flags = 0);


        ///////////////////////////////////////////////////////////////////////
        ///            ДАТАГРАММНЫЙ ОБМЕН (SOCK_DGRAM, LINUX)               ///
        ///////////////////////////////////////////////////////////////////////
        /**
         * @brief Отправляет датаграмму на указанный путь Unix-сокета без предварительного `Connect()` (`SOCK_DGRAM`).
         * @param [in] data  Указатель на буфер данных (не может быть `nullptr` при `size > 0`).
         * @param [in] size  Размер датаграммы в байтах (`0..INT_MAX`; при `0` возвращает `0` без отправки).
         * @param [in] path  Путь к целевому Unix-сокету (от 1 до `MaxPathLength()` байтов).
         * @param [in] flags Дополнительные флаги `::sendto()` (по умолчанию `0`).
         * @return Число отправленных байтов (`>= 0`) при успехе; `-1` при ошибке (код в `GET_NET_ERROR()`).
         * @note Исключения не выбрасывает.
         */
        int SendTo(const char* data, size_t size, const std::string& path, int flags = 0) noexcept;
        /**
         * @brief Отправляет строку как датаграмму на указанный путь Unix-сокета (`SOCK_DGRAM`).
         * @param [in] data  Строка данных для отправки.
         * @param [in] path  Путь к целевому Unix-сокету.
         * @param [in] flags Дополнительные флаги `::sendto()` (по умолчанию `0`).
         * @return Число отправленных байтов (`>= 0`) при успехе; `-1` при ошибке.
         * @note Исключения не выбрасывает.
         */
        int SendTo(const std::string& data, const std::string& path, int flags = 0) noexcept;
        /**
         * @brief Принимает датаграмму от Unix-сокета и извлекает путь отправителя (`SOCK_DGRAM`).
         * @param [out] data    Буфер для записи принятых байтов (не может быть `nullptr`).
         * @param [in]  size    Размер приёмного буфера (`1..INT_MAX`).
         * @param [out] outPath Путь к сокету отправителя (пустая строка, если отправитель не привязан или при ошибке).
         * @param [in]  flags   Дополнительные флаги `::recvfrom()` (по умолчанию `0`).
         * @return Число принятых байтов (`>= 0`) при успехе; `-1` при ошибке (код в `GET_NET_ERROR()`).
         * @throws std::bad_alloc При нехватке памяти для записи строки `outPath`.
         */
        int RecvFrom(char* data, size_t size, std::string& outPath, int flags = 0);


        ///////////////////////////////////////////////////////////////////////
        ///            ОЖИДАНИЕ СОБЫТИЙ, ТАЙМАУТЫ И БУФЕРЫ                  ///
        ///////////////////////////////////////////////////////////////////////
        /**
         * @brief Возвращает число байтов в буфере приёма ядра, готовых к немедленному чтению (`FIONREAD`).
         * @return Число доступных байтов (`>= 0`); `-1` при закрытом сокете или ошибке ОС.
         * @note Исключения не выбрасывает.
         */
        int Available() const;
        /**
         * @brief Проверяет через `poll`/`WSAPoll`, готов ли сокет к чтению или приёму подключения (`Accept`).
         * @param [in] timeoutMs Время ожидания в миллисекундах (`0` — мгновенная проверка; `< 0` — бесконечно).
         * @return `true`, если сокет готов к чтению; `false` при таймауте, закрытом сокете или ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool PollRead(long timeoutMs = 0) const noexcept;
        /**
         * @brief Проверяет через `poll`/`WSAPoll`, готов ли сокет к отправке данных без блокировки.
         * @param [in] timeoutMs Время ожидания в миллисекундах (`0` — мгновенная проверка; `< 0` — бесконечно).
         * @return `true`, если сокет готов к записи; `false` при таймауте, закрытом сокете или ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool PollWrite(long timeoutMs = 0) const noexcept;
        /**
         * @brief Переключает блокирующий и неблокирующий режимы работы сокета.
         * @param [in] blocking `true` — блокирующий режим; `false` — неблокирующий.
         * @return `true` при успехе; `false` при закрытом сокете или ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool SetBlocking(bool blocking) noexcept;
        /**
         * @brief Проверяет, работает ли сокет в блокирующем режиме.
         * @return `true` в блокирующем режиме; `false` в неблокирующем.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool IsBlocking() const noexcept;
        /**
         * @brief Устанавливает таймаут для операций отправки (`SO_SNDTIMEO`).
         * @param [in] timeoutMs Таймаут в миллисекундах (`<= 0` — отключить таймаут).
         * @return `0` при успехе; `-1` при закрытом сокете или ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int SetSendTimeout(int timeoutMs) noexcept;
        /**
         * @brief Устанавливает таймаут для операций приёма (`SO_RCVTIMEO`).
         * @param [in] timeoutMs Таймаут в миллисекундах (`<= 0` — отключить таймаут).
         * @return `0` при успехе; `-1` при закрытом сокете или ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int SetRecvTimeout(int timeoutMs) noexcept;
        /**
         * @brief Возвращает текущий таймаут отправки (`SO_SNDTIMEO`).
         * @return Таймаут в миллисекундах (`>= 0`); `-1` при закрытом сокете или ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int GetSendTimeout() const noexcept;
        /**
         * @brief Возвращает текущий таймаут приёма (`SO_RCVTIMEO`).
         * @return Таймаут в миллисекундах (`>= 0`); `-1` при закрытом сокете или ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int GetRecvTimeout() const noexcept;
        /**
         * @brief Устанавливает размер системного буфера отправки (`SO_SNDBUF`).
         * @param [in] size Желаемый размер буфера в байтах (строго `> 0`).
         * @return `0` при успехе; `-1` при неверном размере (`SOCK_EINVAL`), закрытом сокете или ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int SetSendBufferSize(int size) noexcept;
        /**
         * @brief Устанавливает размер системного буфера приёма (`SO_RCVBUF`).
         * @param [in] size Желаемый размер буфера в байтах (строго `> 0`).
         * @return `0` при успехе; `-1` при неверном размере (`SOCK_EINVAL`), закрытом сокете или ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int SetRecvBufferSize(int size) noexcept;
        /**
         * @brief Возвращает фактический размер системного буфера отправки (`SO_SNDBUF`).
         * @return Размер буфера в байтах (`>= 0`) при успехе; `-1` при ошибке.
         * @note Исключения не выбрасывает.
         */
        int GetSendBufferSize() const;
        /**
         * @brief Возвращает фактический размер системного буфера приёма (`SO_RCVBUF`).
         * @return Размер буфера в байтах (`>= 0`) при успехе; `-1` при ошибке.
         * @note Исключения не выбрасывает.
         */
        int GetRecvBufferSize() const;


        ///////////////////////////////////////////////////////////////////////
        ///            ПУТИ, ОЧИСТКА ФАЙЛА И УЧЁТНЫЕ ДАННЫЕ ПИРА            ///
        ///////////////////////////////////////////////////////////////////////
        /**
         * @brief Возвращает локальный путь, к которому привязан сокет (через `::getsockname()`).
         * @return Строка пути к файлу сокета или `""`, если сокет не привязан либо произошла ошибка.
         * @throws std::bad_alloc При нехватке памяти для строки.
         */
        std::string LocalPath() const;
        /**
         * @brief Возвращает путь удалённого Unix-сокета, к которому выполнено подключение (через `::getpeername()`).
         * @return Строка пути к файлу сокета пира или `""`, если сокет не подключён либо пир безымянный.
         * @throws std::bad_alloc При нехватке памяти для строки.
         */
        std::string PeerPath() const;
        /**
         * @brief Возвращает путь, сохранённый внутри этого объекта после `Bind()` для автоудаления.
         * @return Константная ссылка на строку `_boundPath` (пустая, если объект не привязывался сам).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        const std::string& BoundPath() const noexcept;
        /**
         * @brief Включает или отключает автоматическое удаление файла `_boundPath` при закрытии/уничтожении.
         * @param [in] enable `true` — удалять файл сокета автоматически; `false` — оставлять файл на диске.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        void SetAutoUnlink(bool enable) noexcept;
        /**
         * @brief Проверяет, включено ли автоматическое удаление привязанного файла сокета.
         * @return `true`, если автоудаление включено; иначе `false`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool IsAutoUnlink() const noexcept;
        /**
         * @brief Получает PID, UID и GID процесса на другом конце подключённого Unix-сокета (`SO_PEERCRED`, Linux).
         * @param [out] outPid Идентификатор процесса пира (`0` при ошибке).
         * @param [out] outUid Идентификатор пользователя пира (`0` при ошибке).
         * @param [out] outGid Идентификатор группы пира (`0` при ошибке).
         * @return `true` при успехе на Linux; на Windows всегда возвращает `false` и выставляет `SOCK_EOPNOTSUPP`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool GetPeerCredentials(int& outPid, uint32_t& outUid, uint32_t& outGid) const noexcept;
        /**
         * @brief Возвращает максимально допустимую длину пути к файлу Unix-сокета в байтах (без `'\0'`).
         * @return Размер `sizeof(sockaddr_un::sun_path) - 1` (обычно `107` байтов на Windows и Linux).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        static size_t MaxPathLength() noexcept;
        /**
         * @brief Удаляет файл Unix-сокета с диска по указанному пути.
         * @param [in] path Путь к удаляемому файлу сокета.
         * @return `true`, если файл успешно удалён; `false`, если путь пуст или удаление не удалось.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        static bool UnlinkPath(const std::string& path) noexcept;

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

#endif // LIBOTHER_NET_UNIX_SOCKET_H
