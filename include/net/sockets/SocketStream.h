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
 
#ifndef LIBOTHER_NET_STREAM_SOCKET_H
#define LIBOTHER_NET_STREAM_SOCKET_H


#include "Socket.h"
#include "ByteBuffer.h"


namespace other::net::sockets
{
    /**
     * @class SocketStream
     * @brief Потоковая обёртка над классом `Socket` для работы с TCP-соединением как с потоком ввода-вывода.
     *
     * Возможности класса:
     * - буферизованное чтение через внутренний `ByteBuffer` (ленивые 4 КБ ускоряют `ReadLine`/`ReadUntil`
     *   в десятки раз без потери данных при смешивании с `Read`/`ReadExactly`/`ReadPacket`);
     * - защита от DoS через ограничение `maxLength` в `ReadLine`/`ReadUntil` и `maxPacketSize` в `ReadPacket`;
     * - бинарная пакетная передача `ByteBuffer` (`WritePacket`/`ReadPacket` и операторы `<<` / `>>`);
     * - отслеживание состояния потока (`IsGood()`, `explicit operator bool()`, `LastError()`, `ClearError()`), как в `std::cin`.
     *
     * Политика обработки ошибок:
     * Сетевые ошибки и ошибки парсинга НЕ выбрасывают исключений наружу — поток переходит в состояние ошибки
     * (`IsGood() == false`, `LastError()` хранит код ошибки), а последующие потоковые операторы `<<` и `>>`
     * в цепочке игнорируются до вызова `ClearError()`. Единственное возможное исключение — `std::bad_alloc`
     * в методах, выделяющих динамическую память (`std::string`, `std::vector`, `ByteBuffer`).
     */
    class SocketStream
    {
    private:
        Socket     _socket;    ///< Внутренний RAII-сокет, которым эксклюзивно владеет `SocketStream`.
        ByteBuffer _readBuf;   ///< Локальный буфер предчтения (`ByteBuffer`) для ускорения построчного чтения.
        bool       _good;      ///< Флаг состояния потока (`true` = последняя операция успешна).
        int        _lastError; ///< Код последней сетевой/потоковой ошибки (`0`, если ошибок не было).

    protected:
        /**
         * @brief Внутренний помощник: возвращает число непрочитанных байтов в локальном буфере предчтения `_readBuf`.
         * @return Количество байтов, уже загруженных из сокета в `_readBuf`, но ещё не отданных пользователю.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        size_t BufferedBytes() const noexcept;
        /**
         * @brief Внутренний помощник: отдаёт 1 байт из `_readBuf` (при опустошении подгружает блок до 4 КБ из сокета).
         *
         * Автоматически повторяет системный вызов при `SOCK_EINTR`.
         * При возврате `0` (штатный EOF) НЕ переводит поток в ошибку, позволяя `ReadLine()` корректно
         * вернуть последнюю строку без завершающего разделителя; при ошибке (`-1`) выставляет ошибку потока.
         * @param [out] outCh Сюда записывается очередной прочитанный байт.
         * @return `1` при успехе; `0` при штатном закрытии соединения удалённой стороной; `-1` при сетевой ошибке.
         * @throws std::bad_alloc При нехватке памяти для первичного выделения буфера предчтения (4 КБ).
         */
        int ReadNextByte(char& outCh);
        /**
         * @brief Внутренний помощник: переводит поток в состояние ошибки (`_good = false`) и сохраняет код ошибки.
         * @param [in] errCode Код ошибки (макрос `SOCK_*` или значение из `GET_NET_ERROR()`).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        void SetStreamError(int errCode) noexcept;

    public:
        /** @brief Размер внутреннего буфера предчтения по умолчанию (4 КБ). */
        static constexpr size_t   DefaultReadBufferSize = 4096;
        /** @brief Максимальная длина строки по умолчанию для `ReadLine` / `ReadUntil` (64 КБ, защита от DoS). */
        static constexpr size_t   DefaultMaxLineLength  = 65536;
        /** @brief Максимальный размер одного бинарного пакета `ByteBuffer` по умолчанию (64 МБ). */
        static constexpr uint32_t DefaultMaxPacketSize  = 64U * 1024U * 1024U;

        /**
         * @brief Создаёт потоковую обёртку, забирая владение существующим сокетом через `std::move`.
         *
         * Локальный буфер предчтения выделяется лениво при первом построчном чтении, поэтому конструктор
         * не выполняет динамических аллокаций.
         * @param [in,out] socket Подключённый объект `Socket` (после вызова исходный `socket` становится пустым).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        explicit SocketStream(Socket& socket) noexcept;
        /**
         * @brief Создаёт потоковую обёртку из временного или явно перемещённого сокета (например, `SocketStream(server.Accept())`).
         * @param [in,out] socket Временный объект `Socket`, владение которым передаётся внутрь потока.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        explicit SocketStream(Socket&& socket) noexcept;
        /**
         * @brief Деструктор: закрывает соединение и очищает буфер предчтения через `Dispose()`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        ~SocketStream() noexcept;

        // Копирование запрещено: SocketStream эксклюзивно владеет сокетом.
        SocketStream(const SocketStream&) = delete;
        SocketStream& operator=(const SocketStream&) = delete;
        /**
         * @brief Конструктор перемещения: переносит внутренний сокет, буфер предчтения и состояние потока.
         * @param [in,out] other Исходный `SocketStream` (после перемещения становится закрытым с `_good = false`).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        SocketStream(SocketStream&& other) noexcept;
        /**
         * @brief Оператор перемещающего присваивания: закрывает текущий поток и переносит состояние из `other`.
         * @param [in,out] other Исходный `SocketStream` (после перемещения обнуляется).
         * @return Ссылка на текущий объект (`*this`).
         * @note Гарантированно не выбрасывает исключений (`noexcept`). Безопасен при самоприсваивании.
         */
        SocketStream& operator=(SocketStream&& other) noexcept;


		///////////////////////////////////////////////////////////////////////
        ///         СОСТОЯНИЕ ПОТОКА, ТАЙМАУТЫ И СВОЙСТВА                   ///
        ///////////////////////////////////////////////////////////////////////
        /**
         * @brief Проверяет, находится ли поток в исправном состоянии (без ошибок чтения/записи/парсинга).
         * @return `true`, если ошибок не было (или после `ClearError()`); `false` после любой неудачной операции.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool IsGood() const noexcept;
        /**
         * @brief Позволяет проверять успешность потоковых операций прямо в условии: `if (stream >> value)`.
         * @return Значение `IsGood()` (`true` = всё в порядке, `false` = ошибка).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        explicit operator bool() const noexcept;
        /**
         * @brief Возвращает код последней ошибки, зафиксированной в потоке.
         * @return `0`, если ошибок не было; иначе код `SOCK_*` / системный код ошибки.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int LastError() const noexcept;
        /**
         * @brief Сбрасывает флаг ошибки потока обратно в исправное состояние (`_good = true`, `_lastError = 0`).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        void ClearError() noexcept;
        /**
         * @brief Возвращает текущий таймаут записи (`SO_SNDTIMEO`).
         * @return Таймаут в миллисекундах (`> 0`) или `-1`, если таймаут не ограничен / сокет закрыт.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int GetWriteTimeout() const noexcept;
        /**
         * @brief Устанавливает таймаут записи в миллисекундах (`SO_SNDTIMEO`).
         * @param [in] timeout Таймаут в мс (`-1` или `0` = бесконечно; значения `1..499` округляются до `500` мс).
         * @return `0` при успехе; `-1` при ошибке или закрытом сокете.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int SetWriteTimeout(int timeout) noexcept;
        /**
         * @brief Возвращает текущий таймаут чтения (`SO_RCVTIMEO`).
         * @return Таймаут в миллисекундах (`> 0`) или `-1`, если таймаут не ограничен / сокет закрыт.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int GetReadTimeout() const noexcept;
        /**
         * @brief Устанавливает таймаут чтения в миллисекундах (`SO_RCVTIMEO`).
         * @param [in] timeout Таймаут в мс (`-1` или `0` = бесконечно; значения `1..499` округляются до `500` мс).
         * @return `0` при успехе; `-1` при ошибке или закрытом сокете.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        int SetReadTimeout(int timeout) noexcept;
        /**
         * @brief Указывает, поддерживает ли поток настройку таймаутов.
         * @return Всегда `true`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool CanTimeout() const noexcept;
        /**
         * @brief Проверяет, доступен ли поток для записи данных (сокет открыт и соединение активно).
         * @return `true`, если сокет открыт и соединение активно; `false` иначе.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool CanWrite() const noexcept;
        /**
         * @brief Указывает, поддерживает ли поток произвольную перемотку позиции (`Seek`).
         * @return Всегда `false` (сетевой поток последовательный).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool CanSeek() const noexcept;
        /**
         * @brief Проверяет, доступен ли поток для чтения (в локальном буфере остались байты ИЛИ сокет подключён).
         * @return `true`, если из потока можно читать; `false` иначе.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool CanRead() const noexcept;
        /**
         * @brief Предоставляет прямой изменяемый доступ к внутреннему объекту `Socket` (например, для `SetNoDelay()`).
         * @return Ссылка на внутренний `Socket`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        Socket& SockInternal() noexcept;
        /**
         * @brief Предоставляет константный доступ к внутреннему объекту `Socket` (например, для `RemoteAddress()` или `BytesSent()`).
         * @return Константная ссылка на внутренний `Socket`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        const Socket& SockInternal() const noexcept;


		///////////////////////////////////////////////////////////////////////
        ///           ЗАПИСЬ И ЧТЕНИЕ ДАННЫХ И ПАКЕТОВ                      ///
        ///////////////////////////////////////////////////////////////////////
        /**
         * @brief Отправляет до `size` байт из буфера за один вызов `Socket::Send()` (с повтором при `SOCK_EINTR`).
         * @param [in] buffer Указатель на данные для отправки (не `nullptr`).
         * @param [in] size   Количество байт (`> 0`).
         * @return Число реально отправленных байт (`>= 0`) при успехе; `-1` при ошибке (устанавливает ошибку потока).
         * @note Исключения не выбрасывает.
         */
        int Write(const char* buffer, int size);
        /**
         * @brief Отправляет содержимое вектора байтов.
         * @param [in] data Непустой вектор байтов (размером не более `INT_MAX`).
         * @return Число отправленных байт (`>= 0`) при успехе; `-1` при ошибке или пустом векторе.
         * @note Исключения не выбрасывает.
         */
        int Write(const std::vector<char>& data);
        /**
         * @brief Отправляет строку `std::string` (без завершающего нулевого символа `'\0'`).
         * @param [in] text Непустая строка для отправки (размером не более `INT_MAX`).
         * @return Число отправленных байт (`>= 0`) при успехе; `-1` при ошибке или пустой строке.
         * @note Исключения не выбрасывает.
         */
        int WriteString(const std::string& text);
        /**
         * @brief Гарантированно отправляет все `size` байт в цикле (защита от частичной отправки в TCP и `EINTR`).
         * @param [in] buffer Указатель на данные (не `nullptr`).
         * @param [in] size   Точное количество байт для отправки (`> 0`).
         * @return `true`, если отправлены все `size` байт; `false` при ошибке (переводит поток в состояние ошибки).
         * @note Исключения не выбрасывает.
         */
        bool WriteAll(const char* buffer, int size);
        /**
         * @brief Отправляет `ByteBuffer` как бинарный пакет с фреймингом: 4 байта длины (Big-Endian) + полезная нагрузка.
         * @param [in] buffer Заполненный бинарный буфер (допускается пустой буфер — отправится 4-байтный ноль).
         * @return `true`, если заголовок и тело пакета полностью отправлены; `false` при ошибке или размере `> INT_MAX`.
         * @note Исключения не выбрасывает.
         */
        bool WritePacket(const ByteBuffer& buffer);
        /**
         * @brief Принимает бинарный пакет в `ByteBuffer` с проверкой максимального размера (защита от DoS).
         *
         * После успешного чтения автоматически вызывает `buffer.Rewind()`, чтобы сразу можно было делать `buffer >> ...`.
         * @param [out] buffer        Целевой `ByteBuffer` (очищается перед чтением; при ошибке также очищается).
         * @param [in]  maxPacketSize Максимально допустимый размер полезной нагрузки в байтах (по умолчанию 64 МБ).
         * @return `true` при успешном приёме пакета; `false` при обрыве, сетевой ошибке или превышении `maxPacketSize` (`SOCK_EMSGSIZE`).
         * @throws std::bad_alloc При нехватке памяти для расширения `buffer` до размера пакета.
         */
        bool ReadPacket(ByteBuffer& buffer, uint32_t maxPacketSize = DefaultMaxPacketSize);
        /**
         * @brief Читает до `size` байт (сначала забирает данные из локального `ByteBuffer` предчтения, если они есть).
         * @param [out] buffer Приёмный буфер (не `nullptr`).
         * @param [in]  size   Максимальное число байт для чтения (`> 0`).
         * @return Число прочитанных байт (`> 0`); `0` при штатном закрытии соединения собеседником (EOF);
         *         `-1` при ошибке (переводит поток в состояние ошибки).
         * @note Исключения не выбрасывает.
         */
        int Read(char* buffer, int size);
        /**
         * @brief Гарантированно вычитывает ровно `size` байт (сначала из `_readBuf`, затем добирает из сокета в цикле).
         * @param [out] buffer Приёмный буфер размером не менее `size` байт.
         * @param [in]  size   Точное число байт для чтения (`> 0`).
         * @return `true`, если успешно вычитаны все `size` байт; `false` при обрыве или ошибке (выставляет ошибку потока).
         * @note Исключения не выбрасывает.
         */
        bool ReadExactly(char* buffer, int size);
        /**
         * @brief Гарантированно вычитывает ровно `size` байт и возвращает их в векторе.
         * @param [in] size Точное число байт для чтения (`> 0`).
         * @return Вектор из `size` байт при успехе; пустой вектор при `size <= 0` (`SOCK_EINVAL`), обрыве или ошибке.
         * @throws std::bad_alloc При нехватке памяти для выделения `std::vector<char>`.
         */
        std::vector<char> ReadBytes(int size);
        /**
         * @brief Гарантированно вычитывает ровно `size` байт и возвращает их как `std::string`.
         * @param [in] size Точное число байт для чтения (`> 0`).
         * @return Строка длиной `size` при успехе; пустая строка `""` при `size <= 0` (`SOCK_EINVAL`), обрыве или ошибке.
         * @throws std::bad_alloc При нехватке памяти для выделения строки.
         */
        std::string ReadString(int size);
        /**
         * @brief Буферизованно читает строку до символа `delimiter` (по умолчанию `'\n'`), отбрасывая один завершающий `'\r'` перед `'\n'`.
         * @param [in] delimiter Символ конца строки (не включается в возвращаемый результат).
         * @param [in] maxLength Максимально допустимое число принятых байтов до разделителя, включая `'\r'` (`0` = без ограничения; при превышении ставит `SOCK_EMSGSIZE`).
         * @return Прочитанная строка; при ошибке, пустом EOF или превышении `maxLength` возвращает `""` и выставляет ошибку потока.
         * @throws std::bad_alloc При нехватке памяти для буфера предчтения или возвращаемой строки.
         */
        std::string ReadLine(char delimiter = '\n', size_t maxLength = DefaultMaxLineLength);
        /**
         * @brief Буферизованно читает поток до появления многосимвольной подстроки `delimiter` (например `"\r\n\r\n"` в HTTP).
         * @param [in] delimiter Непустая строка-разделитель (сам разделитель удаляется из результата).
         * @param [in] maxLength Максимально допустимая длина данных до разделителя (`0` = без ограничения; защита от DoS).
         * @return Строка до разделителя; пустая строка `""` при ошибке/превышении `maxLength` или накопленный остаток при EOF (с выставлением `SOCK_ENOTCONN`).
         * @throws std::bad_alloc При нехватке памяти для буфера предчтения или возвращаемой строки.
         */
        std::string ReadUntil(const std::string& delimiter, size_t maxLength = DefaultMaxLineLength);
        /**
         * @brief Возвращает общее число байтов, доступных для немедленного чтения (в `_readBuf` + в буфере ядра ОС).
         * @return Количество доступных байт (`>= 0`, ограничено `INT_MAX`) или `-1`, если `_readBuf` пуст, а сокет закрыт/вернул ошибку.
         * @note Исключения не выбрасывает.
         */
        int Available() const;
        /**
         * @brief Заглушка совместимости с потоковыми интерфейсами (TCP отправляет данные без локального буфера записи).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        void Flush() noexcept;
        /**
         * @brief Закрывает внутреннее соединение и очищает локальный буфер предчтения `_readBuf`.
         * @param [in] timeout Таймаут `SO_LINGER` в миллисекундах (`0` = немедленное закрытие).
         * @return `true` при успешном закрытии; `false`, если сокет уже закрыт или произошла ошибка ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool Close(int timeout = 0) noexcept;
        /**
         * @brief Полностью закрывает внутренний сокет, очищает `_readBuf` и сбрасывает ресурсы.
         * @return `true`, если сокет закрыт (или уже был закрыт); `false` при ошибке ОС.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool Dispose() noexcept;
        /**
         * @brief Ожидает появления данных для чтения не дольше `timeoutMs` миллисекунд.
         * @param [in] timeoutMs Время ожидания в миллисекундах (`0` = проверить сразу; `< 0` = ждать бесконечно).
         * @return `true`, если данные уже есть в `_readBuf` либо пришли из сокета за `timeoutMs`; `false` при таймауте/ошибке.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool WaitForData(int timeoutMs) const noexcept;
        /**
         * @brief Форматирует строку в стиле `printf` и гарантированно отправляет её целиком через `WriteAll()`.
         * @param [in] format Строка формата в стиле `printf` (не `nullptr`).
         * @param [in] ...    Аргументы, соответствующие спецификаторам в `format`.
         * @return Количество отправленных байт (`>= 0`) при успехе; `-1` при ошибке форматирования или отправки.
         * @throws std::bad_alloc При нехватке памяти для временного буфера форматирования.
         */
        int WriteFormat(const char* format, ...);
        /**
         * @brief Читает одну строку до `'\n'` и разбирает её на переданные переменные через `std::istringstream` (в классической локали).
         * @tparam Args Типы выходных переменных (должны поддерживать оператор `>>` из `std::istream`).
         * @param [out] args Переменные, в которые будут записаны разобранные значения.
         * @return `true`, если строка прочитана и все переменные успешно разобраны; `false` при ошибке чтения/парсинга (ставит ошибку потока).
         * @throws std::bad_alloc При нехватке памяти для чтения строки или создания `std::istringstream`.
         */
        template<typename... Args>
        bool ReadFormat(Args&... args)
        {
            // Считываем очередную строку до символа переноса.
            std::string line = ReadLine('\n');
            if (line.empty())
            {
                // Если пришла пустая строка без сетевой ошибки — фиксируем ошибку формата.
                if (_good)
                    SetStreamError(SOCK_EINVAL);
                return false;
            }

            std::istringstream iss(line);
			
            // Фиксируем классическую C-локаль, чтобы десятичная точка '.' не зависела от локали системы.
            iss.imbue(std::locale::classic());

            // Явный static_cast<bool> обязателен для случая с 1 аргументом (explicit operator bool у std::istream).
            const bool ok = (static_cast<bool>(iss >> args) && ...);
            if (!ok)
                SetStreamError(SOCK_EINVAL);
            return ok;
        }

        
		///////////////////////////////////////////////////////////////////////
        ///            ПОТОКОВЫЕ ОПЕРАТОРЫ ЗАПИСИ (<<)                      ///
        ///////////////////////////////////////////////////////////////////////
        /**
         * @brief Гарантированно отправляет строку `std::string` без добавления `'\n'` (при `!IsGood()` игнорируется; пустая строка безопасна).
         * @param [in] text Строка для отправки.
         * @return Ссылка на текущий поток (`*this`) для цепочек `stream << a << b`.
         * @note При ошибке переводит поток в состояние ошибки (`IsGood() == false`). Исключения не выбрасывает.
         */
        SocketStream& operator<<(const std::string& text);
        /**
         * @brief Гарантированно отправляет C-строку в поток (при `nullptr` выставляет `SOCK_EINVAL`; пустая `""` безопасна).
         * @param [in] text Указатель на нуль-терминированную строку.
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения не выбрасывает.
         */
        SocketStream& operator<<(const char* text);
        /**
         * @brief Гарантированно отправляет логическое значение в текстовом виде (`"true\n"` или `"false\n"`).
         * @param [in] value Логическое значение.
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения не выбрасывает.
         */
        SocketStream& operator<<(bool value);
        /**
         * @brief Гарантированно отправляет ровно один символ (1 байт) без добавления `'\n'`.
         * @param [in] value Символ для отправки.
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения не выбрасывает.
         */
        SocketStream& operator<<(char value);
        /**
         * @brief Гарантированно отправляет `int8_t` (`-128..127`) в текстовом виде с завершающим `'\n'`.
         * @param [in] value Знаковое 8-битное целое.
         * @return Ссылка на текущий поток (`*this`).
         * @throws std::bad_alloc При нехватке памяти для форматирования числа.
         */
        SocketStream& operator<<(int8_t value);
        /**
         * @brief Гарантированно отправляет `int16_t` в текстовом виде с завершающим `'\n'`.
         * @param [in] value Знаковое 16-битное целое.
         * @return Ссылка на текущий поток (`*this`).
         * @throws std::bad_alloc При нехватке памяти для форматирования числа.
         */
        SocketStream& operator<<(int16_t value);
        /**
         * @brief Гарантированно отправляет `int32_t` в текстовом виде с завершающим `'\n'`.
         * @param [in] value Знаковое 32-битное целое.
         * @return Ссылка на текущий поток (`*this`).
         * @throws std::bad_alloc При нехватке памяти для форматирования числа.
         */
        SocketStream& operator<<(int32_t value);
        /**
         * @brief Гарантированно отправляет `int64_t` в текстовом виде с завершающим `'\n'`.
         * @param [in] value Знаковое 64-битное целое.
         * @return Ссылка на текущий поток (`*this`).
         * @throws std::bad_alloc При нехватке памяти для форматирования числа.
         */
        SocketStream& operator<<(int64_t value);
        /**
         * @brief Гарантированно отправляет `uint8_t` (`0..255`) в текстовом виде с завершающим `'\n'`.
         * @param [in] value Беззнаковое 8-битное целое.
         * @return Ссылка на текущий поток (`*this`).
         * @throws std::bad_alloc При нехватке памяти для форматирования числа.
         */
        SocketStream& operator<<(uint8_t value);
        /**
         * @brief Гарантированно отправляет `uint16_t` в текстовом виде с завершающим `'\n'`.
         * @param [in] value Беззнаковое 16-битное целое.
         * @return Ссылка на текущий поток (`*this`).
         * @throws std::bad_alloc При нехватке памяти для форматирования числа.
         */
        SocketStream& operator<<(uint16_t value);
        /**
         * @brief Гарантированно отправляет `uint32_t` в текстовом виде с завершающим `'\n'`.
         * @param [in] value Беззнаковое 32-битное целое.
         * @return Ссылка на текущий поток (`*this`).
         * @throws std::bad_alloc При нехватке памяти для форматирования числа.
         */
        SocketStream& operator<<(uint32_t value);
        /**
         * @brief Гарантированно отправляет `uint64_t` в текстовом виде с завершающим `'\n'`.
         * @param [in] value Беззнаковое 64-битное целое.
         * @return Ссылка на текущий поток (`*this`).
         * @throws std::bad_alloc При нехватке памяти для форматирования числа.
         */
        SocketStream& operator<<(uint64_t value);
        /**
         * @brief Гарантированно отправляет `float` в классической локали с точностью 9 цифр и завершающим `'\n'`.
         * @param [in] value Число `float`.
         * @return Ссылка на текущий поток (`*this`).
         * @throws std::bad_alloc При нехватке памяти для форматирования числа.
         */
        SocketStream& operator<<(float value);
        /**
         * @brief Гарантированно отправляет `double` в классической локали с точностью 17 цифр и завершающим `'\n'`.
         * @param [in] value Число `double`.
         * @return Ссылка на текущий поток (`*this`).
         * @throws std::bad_alloc При нехватке памяти для форматирования числа.
         */
        SocketStream& operator<<(double value);
        /**
         * @brief Отправляет бинарный `ByteBuffer` с 4-байтным заголовком длины (эквивалент `WritePacket()`).
         * @param [in] buffer Бинарный буфер для отправки.
         * @return Ссылка на текущий поток (`*this`).
         * @note При ошибке переводит поток в состояние ошибки (`IsGood() == false`). Исключения не выбрасывает.
         */
        SocketStream& operator<<(const ByteBuffer& buffer);


		///////////////////////////////////////////////////////////////////////
        ///            ПОТОКОВЫЕ ОПЕРАТОРЫ ЧТЕНИЯ (>>)                      ///
        ///////////////////////////////////////////////////////////////////////
        /**
         * @brief Читает строку до символа `'\n'` (отбрасывая `'\r'`; при `!IsGood()` операция пропускается).
         * @param [out] text Сюда записывается прочитанная строка.
         * @return Ссылка на текущий поток (`*this`).
         * @throws std::bad_alloc При нехватке памяти для строки.
         */
        SocketStream& operator>>(std::string& text);
        /**
         * @brief Читает логическое значение (`"true"`/`"1"` или `"false"`/`"0"`).
         * @param [out] value Сюда записывается результат (при ошибке парсинга значение не изменяется, ставится `SOCK_EINVAL`).
         * @return Ссылка на текущий поток (`*this`).
         * @throws std::bad_alloc При нехватке памяти для чтения строки.
         */
        SocketStream& operator>>(bool& value);
        /**
         * @brief Читает ровно 1 символ (1 байт) из потока.
         * @param [out] value Сюда записывается прочитанный символ (или `'\0'` при обрыве/ошибке).
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения не выбрасывает.
         */
        SocketStream& operator>>(char& value);
        /**
         * @brief Читает строку и строго парсит её как `int8_t` (`-128..127`, без мусора в конце).
         * @param [out] value Сюда записывается число (при ошибке парсинга не изменяется, поток переходит в ошибку).
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения парсинга перехватываются внутри; при ошибке выставляется `SOCK_EINVAL`.
         */
        SocketStream& operator>>(int8_t& value);
        /**
         * @brief Читает строку и строго парсит её как `int16_t` (`-32768..32767`).
         * @param [out] value Сюда записывается число (при ошибке парсинга не изменяется).
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения парсинга перехватываются внутри; при ошибке выставляется `SOCK_EINVAL`.
         */
        SocketStream& operator>>(int16_t& value);
        /**
         * @brief Читает строку и строго парсит её как `int32_t`.
         * @param [out] value Сюда записывается число (при ошибке парсинга не изменяется).
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения парсинга перехватываются внутри; при ошибке выставляется `SOCK_EINVAL`.
         */
        SocketStream& operator>>(int32_t& value);
        /**
         * @brief Читает строку и строго парсит её как `int64_t`.
         * @param [out] value Сюда записывается число (при ошибке парсинга не изменяется).
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения парсинга перехватываются внутри; при ошибке выставляется `SOCK_EINVAL`.
         */
        SocketStream& operator>>(int64_t& value);
        /**
         * @brief Читает строку и строго парсит её как `uint8_t` (`0..255`; отрицательные числа отклоняются).
         * @param [out] value Сюда записывается число (при ошибке парсинга не изменяется).
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения парсинга перехватываются внутри; при ошибке выставляется `SOCK_EINVAL`.
         */
        SocketStream& operator>>(uint8_t& value);
        /**
         * @brief Читает строку и строго парсит её как `uint16_t` (`0..65535`; отрицательные числа отклоняются).
         * @param [out] value Сюда записывается число (при ошибке парсинга не изменяется).
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения парсинга перехватываются внутри; при ошибке выставляется `SOCK_EINVAL`.
         */
        SocketStream& operator>>(uint16_t& value);
        /**
         * @brief Читает строку и строго парсит её как `uint32_t` (отрицательные числа отклоняются).
         * @param [out] value Сюда записывается число (при ошибке парсинга не изменяется).
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения парсинга перехватываются внутри; при ошибке выставляется `SOCK_EINVAL`.
         */
        SocketStream& operator>>(uint32_t& value);
        /**
         * @brief Читает строку и строго парсит её как `uint64_t` (отрицательные числа отклоняются).
         * @param [out] value Сюда записывается число (при ошибке парсинга не изменяется).
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения парсинга перехватываются внутри; при ошибке выставляется `SOCK_EINVAL`.
         */
        SocketStream& operator>>(uint64_t& value);
        /**
         * @brief Читает строку и строго парсит её как конечное число `float` в классической локали (`NaN` и `Inf` отклоняются).
         * @param [out] value Сюда записывается число (при ошибке парсинга не изменяется).
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения парсинга перехватываются внутри; при ошибке выставляется `SOCK_EINVAL`.
         */
        SocketStream& operator>>(float& value);
        /**
         * @brief Читает строку и строго парсит её как конечное число `double` в классической локали (`NaN` и `Inf` отклоняются).
         * @param [out] value Сюда записывается число (при ошибке парсинга не изменяется).
         * @return Ссылка на текущий поток (`*this`).
         * @note Исключения парсинга перехватываются внутри; при ошибке выставляется `SOCK_EINVAL`.
         */
        SocketStream& operator>>(double& value);
        /**
         * @brief Принимает бинарный пакет в `ByteBuffer` (эквивалент `ReadPacket()` с лимитом `DefaultMaxPacketSize`).
         * @param [out] buffer Целевой `ByteBuffer` (очищается, заполняется и перематывается в начало).
         * @return Ссылка на текущий поток (`*this`).
         * @throws std::bad_alloc При нехватке памяти для расширения `buffer`.
         */
        SocketStream& operator>>(ByteBuffer& buffer);
    };
}

#endif // LIBOTHER_NET_STREAM_SOCKET_H
