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
 
#ifndef LIBOTHER_NET_SSL_SOCKET_H
#define LIBOTHER_NET_SSL_SOCKET_H


#include "Socket.h"


namespace other::net::sockets
{
	/**
     * @brief Зарезервированный класс.
     */
    class SSLSocket
    {
    private:
        Socket _socket; ///< Базовый системный сокет ОС под управлением RAII.
        

    public:
        ///////////////////////////////////////////////////////////////////////
        ///                  КОНСТРУКТОРЫ И ДЕСТРУКТОР                      ///
        ///////////////////////////////////////////////////////////////////////
        /**
         * @brief Создаёт пустой (неинициализированный) объект `SSLSocket`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        SSLSocket() noexcept;
        /**
         * @brief Деструктор: освобождает TLS/SSL-ресурсы и закрывает базовый сокет.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        ~SSLSocket() noexcept;
		/**
         * @brief Конструктор перемещения: переносит владение дескриптором, метаданными и статистикой из `other`.
         * @param [in,out] other Исходный объект `SSLSocket`; после перемещения становится закрытым и обнулённым.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        SSLSocket(SSLSocket&& other) noexcept;
        /**
         * @brief Оператор перемещающего присваивания: закрывает текущий сокет (если открыт) и забирает ресурсы `other`.
         * @param [in,out] other Исходный объект `SSLSocket`; после перемещения становится закрытым и обнулённым.
         * @return Ссылка на текущий объект (`*this`).
         * @note Безопасен при самоприсваивании. Гарантированно не выбрасывает исключений (`noexcept`).
         */
        SSLSocket& operator=(SSLSocket&& other) noexcept;
        // Копирование запрещено: одним системным дескриптором может владеть только один объект SSLSocket.
        SSLSocket(const SSLSocket&) = delete;
        SSLSocket& operator=(const SSLSocket&) = delete;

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

#endif // LIBOTHER_NET_SSL_SOCKET_H
