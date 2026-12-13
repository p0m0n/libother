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

#ifndef LIBOTHER_COMPILERDEFS_H
#define LIBOTHER_COMPILERDEFS_H


///////////////////////////////////////////////////////////////////////////
///                   ОПРЕДЕЛЕНИЕ ЦЕЛЕВОЙ ПЛАТФОРМЫ                     ///
///////////////////////////////////////////////////////////////////////////

/// Числовой идентификатор для платформы Windows.
#define LIBOTHER_PLATFORM_WINDOWS          0
/// Числовой идентификатор для Unix/Linux-подобных систем.
#define LIBOTHER_PLATFORM_UNIX             1
/// Числовой идентификатор для платформ Apple (macOS/iOS toolchain).
#define LIBOTHER_PLATFORM_APPLE            2

// Определяем текущую платформу на этапе препроцессора.
#if defined( _WIN32 ) || defined( _WIN64 )
#  define LIBOTHER_PLATFORM          LIBOTHER_PLATFORM_WINDOWS
#elif defined( __APPLE__ )
#  define LIBOTHER_PLATFORM          LIBOTHER_PLATFORM_APPLE
#else
#  define LIBOTHER_PLATFORM          LIBOTHER_PLATFORM_UNIX
#endif


///////////////////////////////////////////////////////////////////////////
///                     ОПРЕДЕЛЕНИЕ КОМПИЛЯТОРА                         ///
///////////////////////////////////////////////////////////////////////////

/// Числовой идентификатор для компилятора Microsoft Visual C++.
#define LIBOTHER_COMPILER_MICROSOFT          0
/// Числовой идентификатор для компилятора GCC.
#define LIBOTHER_COMPILER_GNU                1
/// Числовой идентификатор для компилятора Intel.
#define LIBOTHER_COMPILER_INTEL              2
/// Числовой идентификатор для компилятора Clang.
#define LIBOTHER_COMPILER_CLANG              3

// Определяем используемый компилятор.
// Intel и Clang проверяются до _MSC_VER и __GNUC__, так как clang-cl и icx могут определять _MSC_VER/__GNUC__ для совместимости.
#if defined( __INTEL_LLVM_COMPILER ) || defined( __INTEL_COMPILER )
#  define LIBOTHER_COMPILER          LIBOTHER_COMPILER_INTEL
#elif defined( __clang__ )
#  define LIBOTHER_COMPILER          LIBOTHER_COMPILER_CLANG
/// Числовая версия Clang в формате major*10000 + minor*100 + patch.
#  define CLANG_VERSION (__clang_major__ * 10000 + __clang_minor__ * 100 + __clang_patchlevel__)
#elif defined( _MSC_VER )
#  define LIBOTHER_COMPILER          LIBOTHER_COMPILER_MICROSOFT
#elif defined( __GNUC__ )
#  define LIBOTHER_COMPILER          LIBOTHER_COMPILER_GNU
/// Числовая версия GCC в формате major*10000 + minor*100 + patch.
#  define GCC_VERSION (__GNUC__ * 10000 + __GNUC_MINOR__ * 100 + __GNUC_PATCHLEVEL__)
#else
#  error "FATAL ERROR: Unknown compiler."
#endif


///////////////////////////////////////////////////////////////////////////
///                НАСТРОЙКИ CRT И РЕЖИМА ОТЛАДКИ                       ///
///////////////////////////////////////////////////////////////////////////

// На Windows отключаем предупреждения CRT о "небезопасных" C-функциях.
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
#   ifndef _CRT_SECURE_NO_WARNINGS
#       define _CRT_SECURE_NO_WARNINGS
#   endif
#endif

// Если режим отладки явно не задан, вычисляем его по стандартным макросам.
#ifndef LIBOTHER_DEBUG
#   if defined(_DEBUG) || defined(DEBUG) || !defined(NDEBUG)
#       define LIBOTHER_DEBUG 1
#   else
#       define LIBOTHER_DEBUG 0
#   endif
#endif

#endif // LIBOTHER_COMPILERDEFS_H
