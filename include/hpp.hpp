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
 
#ifndef LIBOTHER_HPP_HPP
#define LIBOTHER_HPP_HPP


#include "hpp/basic_number.hpp"


namespace other::hpp
{
    typedef basic_number<int8_t>   int8_n;
    typedef basic_number<int16_t>  int16_n;
    typedef basic_number<int32_t>  int32_n;
    typedef basic_number<int64_t>  int64_n;

    typedef basic_number<uint8_t>  uint8_n;
    typedef basic_number<uint16_t> uint16_n;
    typedef basic_number<uint32_t> uint32_n;
    typedef basic_number<uint64_t> uint64_n;

    typedef basic_number<float>    float_n;
    typedef basic_number<double>   double_n;
}


#endif // LIBOTHER_HPP_HPP
