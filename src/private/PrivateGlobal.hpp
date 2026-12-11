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

/**
 * @file PrivateGlobal.hpp
 * @brief Общие внутренние утилиты библиотеки для локально-независимой работы с числами.
 *
 * @details
 * Этот заголовок предназначен исключительно для внутреннего использования внутри реализации
 * модулей библиотеки и не является частью публичного API.
 *
 * Во многих приложениях пользовательский код меняет глобальную локаль процесса (например, на русскую
 * или немецкую, где разделителем дробной части выступает запятая вместо точки). Сетевые протоколы,
 * сериализаторы и парсеры чисел при этом должны всегда работать по предсказуемым правилам классической
 * C-локали (разделитель — точка). Данный файл предоставляет потокобезопасное RAII-управление
 * числовой C-локалью для Windows и POSIX-систем без изменения глобальной локали всего процесса.
 */

#ifndef LIBOTHER_PRIVATEGLOBAL_HPP
#define LIBOTHER_PRIVATEGLOBAL_HPP

#include "Define.h"

#include <clocale>
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_APPLE
    #include <xlocale.h>
#elif LIBOTHER_PLATFORM != LIBOTHER_PLATFORM_WINDOWS
    #include <locale.h>
#endif


namespace other
{
    /**
     * @class NumericCLocale
     * @brief Потокобезопасный синглтон, владеющий дескриптором классической числовой C-локали.
     *
     * Создаёт системный объект числовой локали `"C"` один раз при первом обращении и хранит его
     * в бессмертном (immortal) объекте в куче до завершения процесса ОС, исключая ошибки порядка
     * разрушения статических объектов (Static Destruction Order Fiasco / UAF). Позволяет форматировать
     * и разбирать числа с точкой `'.'` в качестве десятичного разделителя вне зависимости от
     * региональных настроек приложения.
     *
     * Копирование запрещено; экземпляр доступен только через статический метод `Instance()`.
     */
    class NumericCLocale
    {
    private:
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        _locale_t _locale = nullptr; ///< Системный дескриптор числовой C-локали для Windows CRT.
#else
        locale_t  _locale = static_cast<locale_t>(0); ///< Системный дескриптор числовой C-локали для POSIX.
#endif

        /**
         * @brief Приватный конструктор: инициализирует системный объект числовой локали `"C"`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        NumericCLocale() noexcept
        {
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
            _locale = ::_create_locale(LC_NUMERIC, "C");
#else
            _locale = ::newlocale(LC_NUMERIC_MASK, "C", static_cast<locale_t>(0));
#endif
        }

        /**
         * @brief Приватный деструктор: освобождает системный дескриптор локали, если он был успешно создан.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        ~NumericCLocale() noexcept
        {
#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
            if (_locale != nullptr)
                ::_free_locale(_locale);
#else
            if (_locale != static_cast<locale_t>(0))
                ::freelocale(_locale);
#endif
        }

    public:
        NumericCLocale(const NumericCLocale&) = delete;
        NumericCLocale& operator=(const NumericCLocale&) = delete;

        /**
         * @brief Возвращает единственный бессмертный экземпляр `NumericCLocale` для текущего процесса.
         * @return Константная ссылка на потокобезопасно инициализированный синглтон `NumericCLocale`.
         * @note Размещается в куче без деструктора при завершении процесса, чтобы предотвратить
         *       обращение к освобождённой памяти (UAF) из других статических деструкторов.
         */
        static const NumericCLocale& Instance() noexcept
        {
            static const NumericCLocale* const instance = new NumericCLocale();
            return *instance;
        }

#if LIBOTHER_PLATFORM == LIBOTHER_PLATFORM_WINDOWS
        /**
         * @brief Возвращает нативный дескриптор числовой C-локали для Windows CRT.
         * @return Валидный дескриптор `_locale_t` при успехе или `nullptr`, если ОС не смогла создать локаль.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        _locale_t Handle() const noexcept { return _locale; }
#else
        /**
         * @brief Возвращает нативный дескриптор числовой C-локали для POSIX.
         * @return Валидный дескриптор `locale_t` при успехе или `0`, если ОС не смогла создать локаль.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        locale_t Handle() const noexcept { return _locale; }
#endif
    };

#if LIBOTHER_PLATFORM != LIBOTHER_PLATFORM_WINDOWS
    /**
     * @class ScopedThreadCLocale
     * @brief RAII-переключатель числовой локали текущего потока на `"C"` (для POSIX/Linux).
     *
     * Временно активирует переданную локаль только для вызывающего потока, не затрагивая остальные
     * потоки программы, и гарантированно восстанавливает предыдущую локаль при выходе из области
     * видимости (в том числе при раскрутке стека после исключения).
     *
     * Копирование запрещено; предназначен для размещения исключительно на стеке.
     */
    class ScopedThreadCLocale
    {
    private:
        locale_t _prev = static_cast<locale_t>(0); ///< Сохранённая предыдущая локаль текущего потока для отката в деструкторе.

    public:
        /**
         * @brief Активирует указанную локаль для текущего потока и запоминает предыдущую.
         * @param [in] cLoc Дескриптор локали (обычно из `NumericCLocale::Instance().Handle()`); при `0` переключение не выполняется.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        explicit ScopedThreadCLocale(locale_t cLoc) noexcept
        {
            if (cLoc != static_cast<locale_t>(0))
                _prev = ::uselocale(cLoc);
        }

        /**
         * @brief Восстанавливает исходную локаль текущего потока, сохранённую в конструкторе.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        ~ScopedThreadCLocale() noexcept
        {
            if (_prev != static_cast<locale_t>(0))
                ::uselocale(_prev);
        }

        ScopedThreadCLocale(const ScopedThreadCLocale&) = delete;
        ScopedThreadCLocale& operator=(const ScopedThreadCLocale&) = delete;
    };
#endif

} // !End namespace other

#endif // LIBOTHER_PRIVATEGLOBAL_HPP
