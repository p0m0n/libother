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
 
#ifndef LIBOTHER_BASIC_NUMBER_HPP
#define LIBOTHER_BASIC_NUMBER_HPP


#include <array>            // std::array
#include <bit>              // std::bit_cast
#include <cctype>           // std::isxdigit
#include <charconv>         // std::from_chars
#include <climits>          // CHAR_BIT
#include <concepts>         // std::same_as
#include <cstdint>          // uint8_t, uint16_t, uint32_t, uint64_t, int8_t..int64_t
#include <cstring>          // std::memcpy
#include <fstream>          // std::ifstream, std::ofstream
#include <functional>       // std::hash
#include <iomanip>          // std::setprecision, std::setfill, std::setw
#include <ios>              // std::ios, std::ios_base::failure
#include <istream>          // std::istream
#include <limits>           // std::numeric_limits
#include <locale>           // std::locale::classic
#include <ostream>          // std::ostream
#include <span>             // std::span
#include <sstream>          // std::ostringstream
#include <stdexcept>        // std::invalid_argument, std::out_of_range, std::overflow_error, std::runtime_error
#include <string>           // std::string, std::to_string
#include <type_traits>      // std::is_arithmetic_v, std::is_integral_v, std::is_floating_point_v


#ifdef min
#  undef min
#endif
#ifdef max
#  undef max
#endif


namespace other::hpp
{
    /**
     * @class basic_number
     * @brief Универсальный шаблон-обёртка для арифметических типов данных (кроме `bool`).
     *
     * @tparam T Базовый арифметический тип (целые числа или числа с плавающей точкой: `int`, `float`, `uint64_t` и т.д., исключая `bool`).
     *
     * @details
     * Класс `basic_number` расширяет стандартные числовые типы C++, объединяя их
     * с возможностями безопасной низкоуровневой работы с байтами (`std::bit_cast` / `std::memcpy`),
     * бинарной сериализации и локально-независимого текстового форматирования.
     *
     * Основные возможности:
     * - **Математика и логика**: Арифметические операторы с защитой от деления на ноль и переполнения
     *   `INT_MIN / -1` (`INT_MIN % -1`), операторы сравнения, побитовые операции с проверкой сдвига
     *   и явное приведение к `bool` без нарушения short-circuit вычисления.
     * - **Безопасный доступ к байтам**: Метод `bytes()` и фабрика `from_bytes()` используют `std::bit_cast`
     *   без неопределённого поведения через type-punning объединений (`union`).
     * - **Сериализация**: Запись и чтение бинарного представления с проверкой состояния потока и числа байтов.
     * - **Работа с HEX и строками**: Форматирование в классической C-локали (`to_hex`, `to_hexWithSymbols`, `hashStr`)
     *   и строгий разбор HEX-строк (`setHexValue`) с проверкой разрядности и поддержкой `float`/`double`.
     * - **Потоковый ввод-вывод**: Корректная работа со стандартными потоками `std::ostream` и `std::istream`,
     *   включая числовой вывод/ввод для 8-битных типов `int8_t`/`uint8_t`.
     */

    template <typename T>
    class basic_number
    {
        static_assert(std::is_arithmetic_v<T> && !std::same_as<std::remove_cv_t<T>, bool>,
            "basic_number supports only non-bool arithmetic types");

    public:
        using value_type = T;                  ///< Базовый арифметический тип значения.
        using basic_type = basic_number<T>;    ///< Тип текущего экземпляра шаблона.

    protected:
        value_type _value{};                   ///< Хранимое числовое значение.

    public:
        ///////////////////////////////////////////////////////////////////////
        ///            КОНСТРУКТОРЫ, ФАБРИКА И ДЕСТРУКТОР                   ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Конструктор по умолчанию и конструктор инициализации значением.
         * @param [in] value Начальное значение (по умолчанию `0`).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_number(value_type value = 0) noexcept
            : _value(value)
        {
        }

        /**
         * @brief Явный конструктор инициализации из сырого буфера байтов с проверкой размера.
         * @param [in] bytes Указатель на исходный буфер данных.
         * @param [in] size  Размер буфера в байтах (должен быть не меньше `sizeof(value_type)`).
         * @throws std::invalid_argument Если `bytes == nullptr` или `size < sizeof(value_type)`.
         */
        explicit basic_number(const void* bytes, std::size_t size)
        {
            if (!bytes)
                throw std::invalid_argument("Source buffer is null");
            if (size < sizeof(value_type))
                throw std::invalid_argument("Source buffer is too small");

            std::memcpy(&_value, bytes, sizeof(value_type));
        }

        /**
         * @brief Конструктор инициализации из массива байтов `std::array`.
         * @param [in] bytes Массив байтов размером ровно `sizeof(value_type)`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_number(const std::array<uint8_t, sizeof(value_type)>& bytes) noexcept
            : _value(std::bit_cast<value_type>(bytes))
        {
        }

        /**
         * @brief Фабричный метод безопасного создания числа из фиксированного диапазона байтов `std::span`.
         * @param [in] bytes Диапазон ровно из `sizeof(value_type)` байтов.
         * @return Новый объект `basic_number`, восстановленный из переданных байтов.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        static basic_type from_bytes(std::span<const uint8_t, sizeof(value_type)> bytes) noexcept
        {
            basic_type result;
            std::memcpy(&result._value, bytes.data(), sizeof(value_type));
            return result;
        }

        /**
         * @brief Копирующий конструктор.
         * @param [in] other Ссылка на копируемый объект.
         */
        basic_number(const basic_type& other) noexcept = default;

        /**
         * @brief Перемещающий конструктор.
         * @param [in] other R-value ссылка на перемещаемый объект.
         */
        basic_number(basic_type&& other) noexcept = default;

        /**
         * @brief Деструктор по умолчанию.
         */
        ~basic_number() = default;

        ///////////////////////////////////////////////////////////////////////
        ///           ДОСТУП К ЗНАЧЕНИЮ, БАЙТАМ И ФОРМАТИРОВАНИЕ            ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Возвращает текущее числовое значение.
         * @return Значение типа `value_type`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        value_type value() const noexcept
        {
            return _value;
        }

        /**
         * @brief Экспортирует внутреннее бинарное представление числа в виде массива байтов.
         * @return `std::array<uint8_t, sizeof(value_type)>` с побайтовым представлением значения.
         * @note Использует `std::bit_cast` и гарантированно не выбрасывает исключений (`noexcept`).
         *       Для 80-битного `long double` в 16-байтовом представлении (Linux x86-64) обнуляет
         *       6 байтов выравнивания для полностью детерминированного результата.
         */
        std::array<uint8_t, sizeof(value_type)> bytes() const noexcept
        {
            auto raw = std::bit_cast<std::array<uint8_t, sizeof(value_type)>>(_value);

            // Обнуляем 6 неиспользуемых байтов выравнивания у 80-битного x87 long double (16 байт на Linux x86-64).
            if constexpr (std::same_as<std::remove_cv_t<value_type>, long double> &&
                          sizeof(long double) == 16 &&
                          std::numeric_limits<long double>::digits == 64)
            {
                if constexpr (std::endian::native == std::endian::little)
                {
                    for (std::size_t i = 10; i < raw.size(); ++i)
                        raw[i] = 0;
                }
                else if constexpr (std::endian::native == std::endian::big)
                {
                    for (std::size_t i = 0; i < 6; ++i)
                        raw[i] = 0;
                }
            }

            return raw;
        }

        /**
         * @brief Преобразует значение в десятичную строку в классической C-локали.
         *
         * Для чисел с плавающей точкой используется фиксированный формат с точностью 6 знаков после точки.
         * @return Строковое представление числа.
         */
        std::string to_string() const
        {
            if constexpr (std::is_floating_point_v<value_type>)
            {
                std::ostringstream oss;
                oss.imbue(std::locale::classic());
                oss << std::fixed << std::setprecision(6) << _value;
                return oss.str();
            }
            else
            {
                return std::to_string(_value);
            }
        }

        /**
         * @brief Преобразует битовое представление числа в шестнадцатеричную строку верхнего регистра.
         *
         * Выполняет `std::bit_cast` к беззнаковому целому соответствующей разрядности и форматирует
         * в классической C-локали с дополнением ведущими нулями до `sizeof(value_type) * 2` символов.
         * @return Строка в формате HEX (например, `"000000FF"` или `"40490FDB"`).
         */
        std::string to_hex() const
        {
            std::ostringstream oss;
            oss.imbue(std::locale::classic());
            oss << std::hex << std::uppercase << std::setfill('0')
                << std::setw(static_cast<int>(sizeof(value_type) * 2));

            if constexpr (sizeof(value_type) == 1)
            {
                oss << static_cast<unsigned int>(std::bit_cast<uint8_t>(_value));
            }
            else if constexpr (sizeof(value_type) == 2)
            {
                oss << std::bit_cast<uint16_t>(_value);
            }
            else if constexpr (sizeof(value_type) == 4)
            {
                oss << std::bit_cast<uint32_t>(_value);
            }
            else if constexpr (sizeof(value_type) == 8)
            {
                oss << std::bit_cast<uint64_t>(_value);
            }
            else
            {
                const auto raw = bytes();
                // Выводим байты в порядке big-endian (от старшего к младшему) согласованно с ветками 1/2/4/8 байт.
                if constexpr (std::endian::native == std::endian::little)
                {
                    for (std::size_t i = raw.size(); i > 0; --i)
                    {
                        oss << std::setw(2) << std::setfill('0') << static_cast<unsigned int>(raw[i - 1]);
                    }
                }
                else
                {
                    for (uint8_t b : raw)
                    {
                        oss << std::setw(2) << std::setfill('0') << static_cast<unsigned int>(b);
                    }
                }
            }

            return oss.str();
        }

        /**
         * @brief Преобразует число в HEX-строку с разделением по байтам в порядке хранения в памяти.
         * @return Строка байтов через пробел в классической C-локали (например, `"ff 00 00 00 "`).
         */
        std::string to_hexWithSymbols() const
        {
            std::ostringstream oss;
            oss.imbue(std::locale::classic());
            const auto raw = bytes();
            for (std::size_t i = 0; i < raw.size(); ++i)
            {
                oss << std::setw(2) << std::setfill('0') << std::hex
                    << static_cast<unsigned int>(raw[i]) << " ";
            }
            return oss.str();
        }

        /**
         * @brief Инициализирует значение числа из шестнадцатеричной строки.
         *
         * Поддерживает внешние пробельные символы ASCII и необязательный префикс `0x`/`0X`.
         * Для разбора использует `std::from_chars` с проверкой разрядности целевого типа и
         * `std::bit_cast` для точного восстановления битового представления (включая `float`/`double`).
         * @param [in] hex Строка в формате HEX.
         * @throws std::invalid_argument Если строка пуста или содержит недопустимые символы.
         * @throws std::out_of_range     Если шестнадцатеричное значение не помещается в разрядность `value_type`.
         */
        void setHexValue(const std::string& hex)
        {
            if (hex.empty())
                throw std::invalid_argument("Hex string is empty.");

            const std::size_t first = hex.find_first_not_of(" \t\n\r\f\v");
            if (first == std::string::npos)
                throw std::invalid_argument("Hex string is empty after trimming.");

            const std::size_t last = hex.find_last_not_of(" \t\n\r\f\v");
            std::string_view cleanHex(hex.data() + first, last - first + 1);

            if (cleanHex.size() >= 2 && (cleanHex.starts_with("0x") || cleanHex.starts_with("0X")))
                cleanHex.remove_prefix(2);

            if (cleanHex.empty())
                throw std::invalid_argument("Hex string contains only prefix.");

            uint64_t parsedValue = 0;
            const char* const begin = cleanHex.data();
            const char* const end   = begin + cleanHex.size();
            const auto [ptr, ec]    = std::from_chars(begin, end, parsedValue, 16);

            if (ec == std::errc::result_out_of_range)
                throw std::out_of_range("Hex value exceeds 64-bit range.");
            if (ec != std::errc{} || ptr != end)
                throw std::invalid_argument("Invalid hex character detected.");

            if constexpr (sizeof(value_type) < sizeof(uint64_t))
            {
                const uint64_t maxMask = (uint64_t{1} << (sizeof(value_type) * CHAR_BIT)) - 1ULL;
                if (parsedValue > maxMask)
                    throw std::out_of_range("Hex value exceeds target type bit width.");
            }

            if constexpr (sizeof(value_type) == 1)
            {
                _value = std::bit_cast<value_type>(static_cast<uint8_t>(parsedValue));
            }
            else if constexpr (sizeof(value_type) == 2)
            {
                _value = std::bit_cast<value_type>(static_cast<uint16_t>(parsedValue));
            }
            else if constexpr (sizeof(value_type) == 4)
            {
                _value = std::bit_cast<value_type>(static_cast<uint32_t>(parsedValue));
            }
            else if constexpr (sizeof(value_type) == 8)
            {
                _value = std::bit_cast<value_type>(parsedValue);
            }
            else
            {
                _value = static_cast<value_type>(parsedValue);
            }
        }

        ///////////////////////////////////////////////////////////////////////
        ///            ХЕШИРОВАНИЕ, СРАВНЕНИЕ И СЕРИАЛИЗАЦИЯ                ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Вычисляет хеш-код текущего значения.
         * @return Хеш в формате `std::size_t`.
         */
        std::size_t hash() const noexcept
        {
            return std::hash<value_type>{}(_value);
        }

        /**
         * @brief Возвращает хеш-код `hash()` в виде шестнадцатеричной строки верхнего регистра.
         * @return Строка с HEX-представлением хеша в классической C-локали.
         */
        std::string hashStr() const
        {
            std::ostringstream oss;
            oss.imbue(std::locale::classic());
            oss << std::hex << std::uppercase << hash();
            return oss.str();
        }

        /**
         * @brief Сравнивает текущий объект с другим на равенство значений.
         * @param [in] other Объект для сравнения.
         * @return `true`, если значения идентичны, иначе `false`.
         */
        bool equals(const basic_type& other) const noexcept
        {
            return (_value == other._value);
        }

        /**
         * @brief Записывает бинарное представление числа в файл.
         * @param [in] filename Путь к файлу.
         * @throws std::ios_base::failure При ошибке открытия файла или записи байтов.
         */
        void serialize(const std::string& filename) const
        {
            std::ofstream file(filename, std::ios::binary);
            if (!file)
                throw std::ios_base::failure("Failed to open file for writing");

            const auto raw = bytes();
            file.write(reinterpret_cast<const char*>(raw.data()), static_cast<std::streamsize>(raw.size()));
            if (!file)
                throw std::ios_base::failure("Failed to write value to file");
        }

        /**
         * @brief Считывает бинарное представление числа из файла.
         *
         * Читает данные во временный буфер и обновляет `_value` только при успешном чтении
         * всех `sizeof(value_type)` байтов (строгая гарантия безопасности исключений).
         * @param [in] filename Путь к файлу.
         * @throws std::ios_base::failure При ошибке открытия файла или неполном чтении.
         */
        void deserialize(const std::string& filename)
        {
            std::ifstream file(filename, std::ios::binary);
            if (!file)
                throw std::ios_base::failure("Failed to open file for reading");

            std::array<uint8_t, sizeof(value_type)> raw{};
            file.read(reinterpret_cast<char*>(raw.data()), static_cast<std::streamsize>(raw.size()));
            if (!file || file.gcount() != static_cast<std::streamsize>(raw.size()))
                throw std::ios_base::failure("Failed to read complete value from file");

            _value = std::bit_cast<value_type>(raw);
        }

        ///////////////////////////////////////////////////////////////////////
        ///                    АРИФМЕТИЧЕСКИЕ ОПЕРАТОРЫ                     ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Возвращает сумму текущего числа и `other`.
         * @param [in] other Правый операнд сложения.
         * @return Новый объект `basic_number` с результатом сложения.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_type operator+(const basic_type& other) const noexcept { return basic_type(static_cast<value_type>(_value + other._value)); }

        /**
         * @brief Возвращает разность текущего числа и `other`.
         * @param [in] other Вычитаемый операнд.
         * @return Новый объект `basic_number` с результатом вычитания.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_type operator-(const basic_type& other) const noexcept { return basic_type(static_cast<value_type>(_value - other._value)); }

        /**
         * @brief Возвращает произведение текущего числа и `other`.
         * @param [in] other Множитель.
         * @return Новый объект `basic_number` с результатом умножения.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_type operator*(const basic_type& other) const noexcept { return basic_type(static_cast<value_type>(_value * other._value)); }

        /**
         * @brief Выполняет деление с проверкой деления на ноль и знакового переполнения `MIN / -1`.
         * @param [in] other Делитель.
         * @return Частное от деления.
         * @throws std::runtime_error  При делении на ноль.
         * @throws std::overflow_error При делении минимального знакового целого на `-1`.
         */
        basic_type operator/(const basic_type& other) const
        {
            if (other._value == 0)
                throw std::runtime_error("Division by zero");

            if constexpr (std::is_signed_v<value_type> && std::is_integral_v<value_type>)
            {
                if (_value == std::numeric_limits<value_type>::min() && other._value == static_cast<value_type>(-1))
                    throw std::overflow_error("Signed integer division overflow");
            }

            return basic_type(static_cast<value_type>(_value / other._value));
        }

        /**
         * @brief Вычисляет остаток от деления (только для целочисленных типов) с проверкой на ноль и `MIN % -1`.
         * @param [in] other Делитель.
         * @return Остаток от деления.
         * @throws std::runtime_error  При делении на ноль или вызове для типа с плавающей точкой.
         * @throws std::overflow_error При вычислении остатка минимального знакового целого на `-1`.
         */
        basic_type operator%(const basic_type& other) const
        {
            if constexpr (std::is_integral_v<value_type>)
            {
                if (other._value == 0)
                    throw std::runtime_error("Modulo by zero");

                if constexpr (std::is_signed_v<value_type>)
                {
                    if (_value == std::numeric_limits<value_type>::min() && other._value == static_cast<value_type>(-1))
                        throw std::overflow_error("Signed integer modulo overflow");
                }

                return basic_type(static_cast<value_type>(_value % other._value));
            }
            else
            {
                throw std::runtime_error("Modulo operation is only available for integers");
            }
        }

        ///////////////////////////////////////////////////////////////////////
        ///           АРИФМЕТИЧЕСКИЕ ОПЕРАТОРЫ С ПРИСВАИВАНИЕМ              ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Прибавляет `other` к текущему значению.
         * @param [in] other Прибавляемое значение.
         * @return Ссылка на `*this`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_type& operator+=(const basic_type& other) noexcept { _value = static_cast<value_type>(_value + other._value); return *this; }

        /**
         * @brief Вычитает `other` из текущего значения.
         * @param [in] other Вычитаемое значение.
         * @return Ссылка на `*this`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_type& operator-=(const basic_type& other) noexcept { _value = static_cast<value_type>(_value - other._value); return *this; }

        /**
         * @brief Умножает текущее значение на `other`.
         * @param [in] other Множитель.
         * @return Ссылка на `*this`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_type& operator*=(const basic_type& other) noexcept { _value = static_cast<value_type>(_value * other._value); return *this; }

        /**
         * @brief Выполняет деление с присваиванием с защитой от деления на ноль и `MIN / -1`.
         * @param [in] other Делитель.
         * @return Ссылка на текущий объект.
         * @throws std::runtime_error  При делении на ноль.
         * @throws std::overflow_error При делении минимального знакового целого на `-1`.
         */
        basic_type& operator/=(const basic_type& other)
        {
            if (other._value == 0)
                throw std::runtime_error("Division by zero");

            if constexpr (std::is_signed_v<value_type> && std::is_integral_v<value_type>)
            {
                if (_value == std::numeric_limits<value_type>::min() && other._value == static_cast<value_type>(-1))
                    throw std::overflow_error("Signed integer division overflow");
            }

            _value = static_cast<value_type>(_value / other._value);
            return *this;
        }

        /**
         * @brief Вычисляет остаток от деления с присваиванием с защитой от нуля и `MIN % -1`.
         * @param [in] other Делитель.
         * @return Ссылка на текущий объект.
         * @throws std::runtime_error  При делении на ноль или вызове для типа с плавающей точкой.
         * @throws std::overflow_error При вычислении остатка минимального знакового целого на `-1`.
         */
        basic_type& operator%=(const basic_type& other)
        {
            if constexpr (std::is_integral_v<value_type>)
            {
                if (other._value == 0)
                    throw std::runtime_error("Modulo by zero");

                if constexpr (std::is_signed_v<value_type>)
                {
                    if (_value == std::numeric_limits<value_type>::min() && other._value == static_cast<value_type>(-1))
                        throw std::overflow_error("Signed integer modulo overflow");
                }

                _value = static_cast<value_type>(_value % other._value);
            }
            else
            {
                throw std::runtime_error("Modulo operation is only available for integers");
            }
            return *this;
        }

        /**
         * @brief Оператор копирующего присваивания.
         * @param [in] other Исходный объект `basic_number`.
         * @return Ссылка на `*this`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_type& operator=(const basic_type& other) noexcept
        {
            if (this != &other)
            {
                _value = other._value;
            }
            return *this;
        }

        /**
         * @brief Оператор перемещающего присваивания: копирует значение и обнуляет `other`.
         * @param [in,out] other Перемещаемый объект `basic_number` (после вызова обнуляется).
         * @return Ссылка на `*this`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_type& operator=(basic_type&& other) noexcept
        {
            if (this != &other)
            {
                _value = other._value;
                other._value = 0;
            }
            return *this;
        }

        ///////////////////////////////////////////////////////////////////////
        ///                      ОПЕРАТОРЫ СРАВНЕНИЯ                        ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Проверяет равенство значений.
         * @param [in] other Правый операнд сравнения.
         * @return `true`, если значения равны; иначе `false`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool operator==(const basic_type& other) const noexcept { return _value == other._value; }

        /**
         * @brief Проверяет неравенство значений.
         * @param [in] other Правый операнд сравнения.
         * @return `true`, если значения различаются; иначе `false`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool operator!=(const basic_type& other) const noexcept { return _value != other._value; }

        /**
         * @brief Проверяет, меньше ли текущее значение, чем `other`.
         * @param [in] other Правый операнд сравнения.
         * @return `true`, если `_value < other._value`; иначе `false`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool operator<(const basic_type& other)  const noexcept { return _value < other._value; }

        /**
         * @brief Проверяет, больше ли текущее значение, чем `other`.
         * @param [in] other Правый операнд сравнения.
         * @return `true`, если `_value > other._value`; иначе `false`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool operator>(const basic_type& other)  const noexcept { return _value > other._value; }

        /**
         * @brief Проверяет, меньше ли или равно текущее значение `other`.
         * @param [in] other Правый операнд сравнения.
         * @return `true`, если `_value <= other._value`; иначе `false`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool operator<=(const basic_type& other) const noexcept { return _value <= other._value; }

        /**
         * @brief Проверяет, больше ли или равно текущее значение `other`.
         * @param [in] other Правый операнд сравнения.
         * @return `true`, если `_value >= other._value`; иначе `false`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool operator>=(const basic_type& other) const noexcept { return _value >= other._value; }

        ///////////////////////////////////////////////////////////////////////
        ///        ПОБИТОВЫЕ ОПЕРАТОРЫ (ТОЛЬКО ДЛЯ ЦЕЛЫХ ЧИСЕЛ)             ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Выполняет побитовое И (`&`) с `other`.
         * @param [in] other Правый операнд.
         * @return Результат побитового И.
         * @throws std::runtime_error Если `value_type` не является целочисленным типом.
         */
        basic_type operator&(const basic_type& other) const
        {
            if constexpr (std::is_integral_v<value_type>)
                return basic_type(static_cast<value_type>(_value & other._value));
            else
                throw std::runtime_error("Bitwise operations are only available for integers");
        }

        /**
         * @brief Выполняет побитовое ИЛИ (`|`) с `other`.
         * @param [in] other Правый операнд.
         * @return Результат побитового ИЛИ.
         * @throws std::runtime_error Если `value_type` не является целочисленным типом.
         */
        basic_type operator|(const basic_type& other) const
        {
            if constexpr (std::is_integral_v<value_type>)
                return basic_type(static_cast<value_type>(_value | other._value));
            else
                throw std::runtime_error("Bitwise operations are only available for integers");
        }

        /**
         * @brief Выполняет побитовое исключающее ИЛИ (`^`) с `other`.
         * @param [in] other Правый операнд.
         * @return Результат побитового XOR.
         * @throws std::runtime_error Если `value_type` не является целочисленным типом.
         */
        basic_type operator^(const basic_type& other) const
        {
            if constexpr (std::is_integral_v<value_type>)
                return basic_type(static_cast<value_type>(_value ^ other._value));
            else
                throw std::runtime_error("Bitwise operations are only available for integers");
        }

        /**
         * @brief Выполняет побитовую инверсию (`~`) значения.
         * @return Инвертированное значение.
         * @throws std::runtime_error Если `value_type` не является целочисленным типом.
         */
        basic_type operator~() const
        {
            if constexpr (std::is_integral_v<value_type>)
                return basic_type(static_cast<value_type>(~_value));
            else
                throw std::runtime_error("Bitwise operations are only available for integers");
        }

        /**
         * @brief Выполняет побитовый сдвиг влево с валидацией величины сдвига.
         * @param [in] shift Число бит сдвига (`0 <= shift < sizeof(value_type) * CHAR_BIT`).
         * @return Результат сдвига.
         * @throws std::out_of_range  Если `shift` отрицателен или не меньше разрядности типа в битах.
         * @throws std::runtime_error Если `value_type` не является целочисленным типом.
         */
        basic_type operator<<(int shift) const
        {
            if constexpr (std::is_integral_v<value_type>)
            {
                if (shift < 0 || static_cast<std::size_t>(shift) >= sizeof(value_type) * CHAR_BIT)
                    throw std::out_of_range("Bit shift count is out of range");

                return basic_type(static_cast<value_type>(_value << shift));
            }
            else
            {
                throw std::runtime_error("Bitwise operations are only available for integers");
            }
        }

        /**
         * @brief Выполняет побитовый сдвиг вправо с валидацией величины сдвига.
         * @param [in] shift Число бит сдвига (`0 <= shift < sizeof(value_type) * CHAR_BIT`).
         * @return Результат сдвига.
         * @throws std::out_of_range  Если `shift` отрицателен или не меньше разрядности типа в битах.
         * @throws std::runtime_error Если `value_type` не является целочисленным типом.
         */
        basic_type operator>>(int shift) const
        {
            if constexpr (std::is_integral_v<value_type>)
            {
                if (shift < 0 || static_cast<std::size_t>(shift) >= sizeof(value_type) * CHAR_BIT)
                    throw std::out_of_range("Bit shift count is out of range");

                return basic_type(static_cast<value_type>(_value >> shift));
            }
            else
            {
                throw std::runtime_error("Bitwise operations are only available for integers");
            }
        }

        ///////////////////////////////////////////////////////////////////////
        ///  ПОБИТОВЫЕ ОПЕРАТОРЫ С ПРИСВАИВАНИЕМ (ТОЛЬКО ДЛЯ ЦЕЛЫХ ЧИСЕЛ)   ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Выполняет побитовое И с присваиванием (`&=`).
         * @param [in] other Правый операнд.
         * @return Ссылка на `*this`.
         * @throws std::runtime_error Если `value_type` не является целочисленным типом.
         */
        basic_type& operator&=(const basic_type& other)
        {
            if constexpr (std::is_integral_v<value_type>)
                _value = static_cast<value_type>(_value & other._value);
            else
                throw std::runtime_error("Bitwise operations are only available for integers");
            return *this;
        }

        /**
         * @brief Выполняет побитовое ИЛИ с присваиванием (`|=`).
         * @param [in] other Правый операнд.
         * @return Ссылка на `*this`.
         * @throws std::runtime_error Если `value_type` не является целочисленным типом.
         */
        basic_type& operator|=(const basic_type& other)
        {
            if constexpr (std::is_integral_v<value_type>)
                _value = static_cast<value_type>(_value | other._value);
            else
                throw std::runtime_error("Bitwise operations are only available for integers");
            return *this;
        }

        /**
         * @brief Выполняет побитовое XOR с присваиванием (`^=`).
         * @param [in] other Правый операнд.
         * @return Ссылка на `*this`.
         * @throws std::runtime_error Если `value_type` не является целочисленным типом.
         */
        basic_type& operator^=(const basic_type& other)
        {
            if constexpr (std::is_integral_v<value_type>)
                _value = static_cast<value_type>(_value ^ other._value);
            else
                throw std::runtime_error("Bitwise operations are only available for integers");
            return *this;
        }

        /**
         * @brief Выполняет побитовый сдвиг влево с присваиванием и валидацией величины сдвига.
         * @param [in] shift Число бит сдвига (`0 <= shift < sizeof(value_type) * CHAR_BIT`).
         * @return Ссылка на текущий объект.
         * @throws std::out_of_range  Если `shift` вне допустимого диапазона.
         * @throws std::runtime_error Если `value_type` не является целочисленным типом.
         */
        basic_type& operator<<=(int shift)
        {
            if constexpr (std::is_integral_v<value_type>)
            {
                if (shift < 0 || static_cast<std::size_t>(shift) >= sizeof(value_type) * CHAR_BIT)
                    throw std::out_of_range("Bit shift count is out of range");

                _value = static_cast<value_type>(_value << shift);
            }
            else
            {
                throw std::runtime_error("Bitwise operations are only available for integers");
            }
            return *this;
        }

        /**
         * @brief Выполняет побитовый сдвиг вправо с присваиванием и валидацией величины сдвига.
         * @param [in] shift Число бит сдвига (`0 <= shift < sizeof(value_type) * CHAR_BIT`).
         * @return Ссылка на текущий объект.
         * @throws std::out_of_range  Если `shift` вне допустимого диапазона.
         * @throws std::runtime_error Если `value_type` не является целочисленным типом.
         */
        basic_type& operator>>=(int shift)
        {
            if constexpr (std::is_integral_v<value_type>)
            {
                if (shift < 0 || static_cast<std::size_t>(shift) >= sizeof(value_type) * CHAR_BIT)
                    throw std::out_of_range("Bit shift count is out of range");

                _value = static_cast<value_type>(_value >> shift);
            }
            else
            {
                throw std::runtime_error("Bitwise operations are only available for integers");
            }
            return *this;
        }

        ///////////////////////////////////////////////////////////////////////
        ///                     ЛОГИЧЕСКИЕ ОПЕРАТОРЫ                        ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Явное приведение к `bool` (сохраняет встроенную short-circuit семантику `&&` и `||`).
         * @return `true`, если хранимое значение не равно нулю; иначе `false`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        explicit operator bool() const noexcept { return _value != static_cast<value_type>(0); }

        /**
         * @brief Логическое отрицание значения.
         * @return `true`, если значение равно нулю; иначе `false`.
         */
        bool operator!() const noexcept { return _value == static_cast<value_type>(0); }

        ///////////////////////////////////////////////////////////////////////
        ///            ИНКРЕМЕНТ, ДЕКРЕМЕНТ И ПРИВЕДЕНИЕ ТИПА               ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Префиксный инкремент (`++x`).
         * @return Ссылка на увеличенный текущий объект.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_type& operator++() noexcept { ++_value; return *this; }

        /**
         * @brief Постфиксный инкремент (`x++`).
         * @return Копия объекта до увеличения.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_type operator++(int) noexcept { basic_type temp = *this; ++_value; return temp; }

        /**
         * @brief Префиксный декремент (`--x`).
         * @return Ссылка на уменьшенный текущий объект.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_type& operator--() noexcept { --_value; return *this; }

        /**
         * @brief Постфиксный декремент (`x--`).
         * @return Копия объекта до уменьшения.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        basic_type operator--(int) noexcept { basic_type temp = *this; --_value; return temp; }

        /**
         * @brief Явное преобразование к базовому числовому типу `value_type`.
         * @return Хранимое значение типа `value_type`.
         */
        explicit operator value_type() const noexcept { return _value; }

        ///////////////////////////////////////////////////////////////////////
        ///              ОПЕРАТОРЫ ВВОДА И ВЫВОДА В ПОТОКИ                  ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Выводит число в поток (8-битные `int8_t`/`uint8_t` выводятся как числа, а не ASCII-символы).
         * @param [in,out] os  Выходной поток.
         * @param [in]     num Выводимый объект `basic_number`.
         * @return Ссылка на выходной поток `os`.
         */
        friend std::ostream& operator<<(std::ostream& os, const basic_type& num)
        {
            if constexpr (std::same_as<value_type, int8_t> || std::same_as<value_type, signed char>)
                return os << static_cast<int>(num.value());
            else if constexpr (std::same_as<value_type, uint8_t> || std::same_as<value_type, unsigned char>)
                return os << static_cast<unsigned int>(num.value());
            else
                return os << num.value();
        }

        /**
         * @brief Считывает число из потока (8-битные `int8_t`/`uint8_t` читаются как числа с проверкой диапазона).
         * @param [in,out] is  Входной поток.
         * @param [out]    num Целевой объект `basic_number` (не изменяется при ошибке ввода).
         * @return Ссылка на входной поток `is`.
         */
        friend std::istream& operator>>(std::istream& is, basic_type& num)
        {
            if constexpr (std::same_as<value_type, int8_t> || std::same_as<value_type, signed char>)
            {
                int temp = 0;
                if (is >> temp)
                {
                    if (temp < static_cast<int>(std::numeric_limits<value_type>::min()) ||
                        temp > static_cast<int>(std::numeric_limits<value_type>::max()))
                    {
                        is.setstate(std::ios::failbit);
                    }
                    else
                    {
                        num = static_cast<value_type>(temp);
                    }
                }
            }
            else if constexpr (std::same_as<value_type, uint8_t> || std::same_as<value_type, unsigned char>)
            {
                int temp = 0;
                if (is >> temp)
                {
                    if (temp < 0 || temp > static_cast<int>(std::numeric_limits<value_type>::max()))
                    {
                        is.setstate(std::ios::failbit);
                    }
                    else
                    {
                        num = static_cast<value_type>(temp);
                    }
                }
            }
            else
            {
                value_type temp{};
                if (is >> temp)
                {
                    num = temp;
                }
            }
            return is;
        }


        ///////////////////////////////////////////////////////////////////////
        ///                         ОТЛАДОЧНЫЙ ДАМП                         ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Формирует подробный текстовый дамп значения и характеристик числового типа.
         * @return Строка с диагностическим дампом `basic_number`.
         * @throws std::bad_alloc При нехватке памяти.
         */
        std::string Dump() const
        {
            std::ostringstream stream;
            stream << "=== basic_number Dump ===\n";
            stream << "Value         : " << to_string() << '\n';
            stream << "TypeSize      : " << sizeof(value_type) << " bytes\n";
            stream << "Signed        : " << (std::is_signed_v<value_type> ? "true" : "false") << '\n';
            stream << "FloatingPoint : " << (std::is_floating_point_v<value_type> ? "true" : "false") << '\n';
            return stream.str();
        }
    };
} // !END namespace other::hpp

#endif // LIBOTHER_BASIC_NUMBER_HPP
