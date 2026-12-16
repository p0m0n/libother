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
 
#include "SSLSocket.h"


namespace other::net::sockets
{
	//////////////////////////////////////////////////////////////////////
    ///                  Конструкторы и деструктор                     ///
    //////////////////////////////////////////////////////////////////////
	SSLSocket::SSLSocket() noexcept
        : _socket() // Прямая инициализация пустого сокета без лишнего временного объекта.
    {
    }
	
	SSLSocket::~SSLSocket() noexcept
	{
	}
    
    SSLSocket::SSLSocket(SSLSocket&& other) noexcept : _socket(std::move(other._socket))
    {
    }

    SSLSocket& SSLSocket::operator=(SSLSocket&& other) noexcept
    {
        if (this != &other)
        {
            _socket = std::move(other._socket);
        }
        return *this;
    }

    // Формирует подробный текстовый дамп состояния SSLSocket в виде строки.
    std::string SSLSocket::Dump() const
    {
        std::ostringstream stream;
        stream << "=== SSLSocket Dump ===\n";
        stream << _socket.Dump();
         return stream.str();
    }
}
