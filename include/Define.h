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

#ifndef LIBOTHER_DEFINE_H
#define LIBOTHER_DEFINE_H


///////////////////////////////////////////////////////////////////////////
///            КОНФИГУРАЦИЯ ПРОЕКТА И ПЛАТФОРМЫ                         ///
///////////////////////////////////////////////////////////////////////////
#include "CompilerDefs.h"     // Макросы определения платформы, компилятора и системных опций проекта


///////////////////////////////////////////////////////////////////////////
///            СТАНДАРТНЫЙ ВВОД / ВЫВОД И ПОТОКИ                        ///
///////////////////////////////////////////////////////////////////////////
#include <cstdio>             // Низкоуровневые C-функции ввода-вывода (std::printf, std::sscanf, std::fopen)
#include <filesystem>         // Работа с файловой системой и путями (std::filesystem::path, C++17)
#include <fstream>            // Файловые потоки для чтения и записи (std::ifstream, std::ofstream)
#include <iomanip>            // Манипуляторы форматирования потоков (std::setw, std::setprecision, std::hex)
#include <iostream>           // Стандартные консольные потоки (std::cin, std::cout, std::cerr)
#include <sstream>            // Строковые потоки форматирования (std::stringstream, std::ostringstream)


///////////////////////////////////////////////////////////////////////////
///            КОНТЕЙНЕРЫ И УПРАВЛЕНИЕ ПАМЯТЬЮ (STL)                    ///
///////////////////////////////////////////////////////////////////////////
#include <array>              // Статический массив фиксированной длины (std::array)
#include <map>                // Упорядоченный ассоциативный контейнер «ключ-значение» (std::map)
#include <memory>             // Умные указатели (std::unique_ptr, std::shared_ptr, std::make_shared)
#include <queue>              // Контейнеры-адаптеры: очередь (std::queue) и очередь с приоритетом (std::priority_queue)
#include <vector>             // Динамический массив (std::vector)


///////////////////////////////////////////////////////////////////////////
///            СТРОКИ, ПАРСИНГ И РЕГУЛЯРНЫЕ ВЫРАЖЕНИЯ                   ///
///////////////////////////////////////////////////////////////////////////
#include <cctype>             // Классификация символов (std::isdigit, std::isspace)
#include <charconv>           // Быстрая беспроблемная конвертация чисел без локали (std::from_chars, std::to_chars, C++17)
#include <cstring>            // Операции над байтовыми буферами и C-строками (std::memcpy, std::memset, std::strlen)
#include <regex>              // Регулярные выражения для поиска и валидации текста (std::regex)
#include <string>             // Динамические строки (std::string, std::wstring)
#include <string_view>        // Легковесное представление строки без копирования (std::string_view, C++17)


///////////////////////////////////////////////////////////////////////////
///            АЛГОРИТМЫ, МАТЕМАТИКА И БИТОВЫЕ ОПЕРАЦИИ                 ///
///////////////////////////////////////////////////////////////////////////
#include <algorithm>          // Алгоритмы сортировки, поиска и преобразования (std::sort, std::find, std::clamp)
#include <bit>                // Битовые операции и реинтерпретация типов (std::bit_cast, std::endian, C++20)
#include <climits>            // Целочисленные пределы в стиле C (INT_MAX, INT_MIN, CHAR_BIT)
#include <cmath>              // Математические функции (std::isnan, std::isfinite, std::floor)
#include <limits>             // Числовые пределы типов (std::numeric_limits)
#include <numeric>            // Числовые алгоритмы (std::accumulate, std::gcd, std::iota)


///////////////////////////////////////////////////////////////////////////
///            МНОГОПОТОЧНОСТЬ И СИНХРОНИЗАЦИЯ                          ///
///////////////////////////////////////////////////////////////////////////
#include <atomic>             // Атомарные типы для потокобезопасных операций без мьютексов (std::atomic)
#include <condition_variable> // Условные переменные для ожидания событий между потоками
#include <mutex>              // Мьютексы и RAII-блокировки (std::mutex, std::lock_guard, std::unique_lock)
#include <thread>             // Потоки исполнения (std::thread, std::jthread)


///////////////////////////////////////////////////////////////////////////
///            ВРЕМЯ И ЛОКАЛИЗАЦИЯ                                      ///
///////////////////////////////////////////////////////////////////////////
#include <chrono>             // Часы, интервалы и точки времени высокой точности (std::chrono)
#include <ctime>              // C-функции работы с календарным временем (std::time_t, std::strftime)
#include <locale>             // Локали, кодировки и региональное форматирование (std::locale)


///////////////////////////////////////////////////////////////////////////
///            ТИПЫ, КОНЦЕПТЫ И МЕТАПРОГРАММИРОВАНИЕ                    ///
///////////////////////////////////////////////////////////////////////////
#include <concepts>           // Стандартные концепты и ограничения шаблонов (std::integral, std::same_as, C++20)
#include <cstdarg>            // Работа с переменным числом аргументов (va_list, va_start, va_end)
#include <cstddef>            // Базовые системные типы размеров и смещений (std::size_t, std::ptrdiff_t, std::byte)
#include <cstdint>            // Целочисленные типы фиксированной ширины (int32_t, uint64_t, uint8_t)
#include <functional>         // Функциональные обёртки и связывание (std::function, std::bind)
#include <type_traits>        // Свойства типов и SFINAE на этапе компиляции (std::is_same_v, std::decay_t)


///////////////////////////////////////////////////////////////////////////
///            ОБРАБОТКА ОШИБОК И ОТЛАДКА                               ///
///////////////////////////////////////////////////////////////////////////
#include <cassert>            // Макрос assert() для проверок инвариантов в Debug-сборке
#include <stdexcept>          // Стандартные классы исключений (std::runtime_error, std::invalid_argument)


///////////////////////////////////////////////////////////////////////////
///            ИЗОЛЯЦИЯ ПЛАТФОРМ И МАКРОСЫ СОВМЕСТИМОСТИ                ///
///////////////////////////////////////////////////////////////////////////
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
    // Исключаем из <windows.h> редко используемые подсистемы (включая устаревший <winsock.h>).
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif

    // Запрещаем <windows.h> определять конфликтные макросы min / max, ломающие std::min / std::max.
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif

    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <windows.h>
    #include <mstcpip.h>      // SIO_RCVALL, RCVALL_ON, RCVALL_OFF

    // Страховка на случай, если <windows.h> был подключён до Define.h без NOMINMAX.
    #ifdef min
        #undef min
    #endif
    #ifdef max
        #undef max
    #endif
    #ifdef MIN
        #undef MIN
    #endif
    #ifdef MAX
        #undef MAX
    #endif
    #ifdef ARRAYSIZE
        #undef ARRAYSIZE
    #endif
    #ifdef _ARRAYSIZE
        #undef _ARRAYSIZE
    #endif

    /**
     * @brief Кроссплатформенный псевдоним для `std::sscanf`.
     * @note На Windows используется стандартный `std::sscanf` (а не `sscanf_s`) ради единой сигнатуры
     *       на всех платформах (`_CRT_SECURE_NO_WARNINGS` задан в `CompilerDefs.h`).
     *       Для нового кода предпочтительнее `std::from_chars`.
     */
    #define m_sscanf std::sscanf

    /**
     * @brief Кроссплатформенный псевдоним форматированного вывода в консоль (`printf_s` на Windows).
     */
    #define m_printf printf_s
#else
    /**
     * @brief Кроссплатформенный псевдоним для `std::sscanf` на Linux (POSIX).
     */
    #define m_sscanf std::sscanf

    /**
     * @brief Кроссплатформенный псевдоним форматированного вывода в консоль (`std::printf` на Linux).
     */
    #define m_printf std::printf
#endif


///////////////////////////////////////////////////////////////////////////
///            УНИВЕРСАЛЬНЫЕ ВСПОМОГАТЕЛЬНЫЕ МАКРОСЫ                    ///
///////////////////////////////////////////////////////////////////////////

namespace other::detail
{
    /**
     * @brief Безопасно вычисляет количество элементов статического C-массива на этапе компиляции.
     * @tparam T Тип элементов массива.
     * @tparam N Количество элементов в массиве.
     * @param [in] arr Ссылка на статический C-массив фиксированного размера.
     * @return Количество элементов массива `N`.
     * @note Отклоняет указатели на этапе компиляции, предотвращая ошибки деградации массива в указатель. Гарантированно `noexcept`.
     */
    template <typename T, std::size_t N>
    constexpr std::size_t ArraySize(const T (&arr)[N]) noexcept
    {
        static_cast<void>(arr);
        return N;
    }
}

/**
 * @brief Безопасное вычисление количества элементов статического C-массива на этапе компиляции.
 * @param [in] A Статический C-массив (передача указателя вызовет ошибку компиляции).
 * @note Перенаправляет вызов в шаблон `other::detail::ArraySize`.
 */
#define ARRAY_SIZE(A) (::other::detail::ArraySize(A))

/**
 * @brief Подавляет предупреждения компилятора (`C4100` / `-Wunused-parameter`) для неиспользуемых параметров.
 * @param [in] x Имя неиспользуемой переменной или параметра функции.
 */
#define LIBOTHER_UNUSED(x) static_cast<void>(x)


#endif // LIBOTHER_DEFINE_H
