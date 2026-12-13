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
    ///////////////////////////////////////////////////////////////////////////
    ///              ПСЕВДОНИМЫ ДЛЯ ЗНАКОВЫХ ЦЕЛЫХ ЧИСЕЛ                    ///
    ///////////////////////////////////////////////////////////////////////////

    typedef basic_number<int8_t>   int8_n;   ///< Обёртка над 8-битным знаковым целым (`int8_t`).
    typedef basic_number<int16_t>  int16_n;  ///< Обёртка над 16-битным знаковым целым (`int16_t`).
    typedef basic_number<int32_t>  int32_n;  ///< Обёртка над 32-битным знаковым целым (`int32_t`).
    typedef basic_number<int64_t>  int64_n;  ///< Обёртка над 64-битным знаковым целым (`int64_t`).


    ///////////////////////////////////////////////////////////////////////////
    ///            ПСЕВДОНИМЫ ДЛЯ БЕЗЗНАКОВЫХ ЦЕЛЫХ ЧИСЕЛ                   ///
    ///////////////////////////////////////////////////////////////////////////

    typedef basic_number<uint8_t>  uint8_n;  ///< Обёртка над 8-битным беззнаковым целым (`uint8_t`).
    typedef basic_number<uint16_t> uint16_n; ///< Обёртка над 16-битным беззнаковым целым (`uint16_t`).
    typedef basic_number<uint32_t> uint32_n; ///< Обёртка над 32-битным беззнаковым целым (`uint32_t`).
    typedef basic_number<uint64_t> uint64_n; ///< Обёртка над 64-битным беззнаковым целым (`uint64_t`).


    ///////////////////////////////////////////////////////////////////////////
    ///              ПСЕВДОНИМЫ ДЛЯ ВЕЩЕСТВЕННЫХ ЧИСЕЛ                      ///
    ///////////////////////////////////////////////////////////////////////////

    typedef basic_number<float>    float_n;  ///< Обёртка над вещественным числом одинарной точности (`float`).
    typedef basic_number<double>   double_n; ///< Обёртка над вещественным числом двойной точности (`double`).
}


#endif // LIBOTHER_HPP_HPP
