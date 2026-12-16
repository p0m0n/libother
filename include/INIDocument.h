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

#ifndef LIBOTHER_INI_DOCUMENT_H
#define LIBOTHER_INI_DOCUMENT_H


#include "Define.h"
#include "Utils.h"


namespace other::config
{
    ///////////////////////////////////////////////////////////////////////////
    ///                  КОДИРОВКИ, ОШИБКИ И НАСТРОЙКИ                      ///
    ///////////////////////////////////////////////////////////////////////////

    /**
     * @typedef IniEncoding
     * @brief Псевдоним перечисления кодировок текста из `other::utils::utf8::TextEncoding`.
     */
    using IniEncoding = other::utils::utf8::TextEncoding;

    /**
     * @enum IniErrorCode
     * @brief Коды ошибок чтения, разбора и сохранения INI-документа.
     */
    enum class IniErrorCode
    {
        None = 0,               ///< Ошибок нет.
        FileOpenFailed,         ///< Не удалось открыть файл для чтения или записи.
        FileReadFailed,         ///< Произошла ошибка ввода-вывода при чтении файла или потока.
        FileWriteFailed,        ///< Произошла ошибка ввода-вывода при записи файла или потока.
        InvalidSectionSyntax,   ///< Синтаксическая ошибка в заголовке секции `[Section]` (нет `]`, пустое имя или мусор после `]`).
        InvalidName,            ///< Имя секции или ключа не прошло валидацию.
        MissingDelimiter,       ///< В строке записи отсутствует разделитель `=` (при `allowValuelessKeys == false`).
        EntryWithoutSection,    ///< Встречена пара `key = value` до объявления секции при `allowGlobalSection == false`.
        UnterminatedQuote,      ///< Незакрытая кавычка в значении записи (при `strictQuotes == true`).
        InvalidTrailingChars    ///< Недопустимые символы после закрывающей кавычки значения (при `strictQuotes == true`).
    };

    /**
     * @struct IniError
     * @brief Подробная диагностика последней ошибки операции `INIDocument`.
     */
    struct IniError
    {
        IniErrorCode code    = IniErrorCode::None; ///< Машиночитаемый код ошибки.
        size_t       line    = 0;                  ///< Номер строки (с 1), в которой обнаружена ошибка (`0`, если ошибка файловая).
        std::string  message;                      ///< Человекочитаемое описание причины ошибки.

        /**
         * @brief Проверяет, содержит ли структура ошибку.
         * @return `true`, если `code != IniErrorCode::None`; `false` иначе.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        explicit operator bool() const noexcept { return code != IniErrorCode::None; }

        /**
         * @brief Сбрасывает ошибку в состояние «без ошибок».
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        void Clear() noexcept
        {
            code = IniErrorCode::None;
            line = 0;
            message.clear();
        }
    };

    /**
     * @struct IniOptions
     * @brief Настройки поведения парсера и сериализатора `INIDocument`.
     */
    struct IniOptions
    {
        bool        caseSensitive            = false;                   ///< Учитывать ли регистр в именах секций и ключей (`false` — стандарт Windows INI).
        bool        strictNames              = false;                   ///< Если `true`, имена секций и ключей ограничены `[A-Za-z0-9_]+`.
        bool        strictQuotes             = false;                   ///< Если `false`, составные значения вида `"app.exe" /arg` читаются целиком как сырая строка.
        bool        processEscapes           = false;                   ///< Обрабатывать ли escape-последовательности (`\n`, `\t`, `\"`, `\\`) внутри кавычек.
        bool        allowGlobalSection       = true;                    ///< Разрешать ли ключи до первой секции `[...]` (хранятся под секцией `""`).
        bool        allowInlineComments      = true;                    ///< Распознавать ли `#` и `;` (после пробела/табуляции или закрывающей кавычки) как строчный комментарий.
        bool        allowEmptyValues         = true;                    ///< Разрешать ли пустые значения вида `Key =`.
        bool        allowValuelessKeys       = false;                   ///< Если `true`, строки без `=` в секции трактуются как ключи с пустым значением (удобно для `.inf` и системных списков).
        bool        spacesAroundEquals       = true;                    ///< При сохранении писать `Key = Value` (`true`) или `Key=Value` (`false`).
        bool        blankLineBetweenSections = true;                    ///< Вставлять ли пустую строку между секциями при сохранении.
        bool        atomicSave               = true;                    ///< Записывать файл через временный `.tmp` с последующим переименованием (защита от повреждения).
        char        defaultCommentChar       = ';';                     ///< Символ комментария по умолчанию (`';'` или `'#'`) для новых комментариев.
        std::string lineEnding               = "\n";                    ///< Последовательность перевода строки при сохранении (`"\n"` или `"\r\n"`).
        IniEncoding fallbackEncoding         = IniEncoding::Windows1251;///< Резервная однобайтовая кодировка для файлов без BOM, не являющихся валидным UTF-8.
        IniEncoding saveEncoding             = IniEncoding::Utf8;       ///< Кодировка сохранения (`Auto` сохраняет в исходной кодировке загруженного файла).
    };

    /**
     * @class INIDocument
     * @brief Кроссплатформенный класс для чтения, редактирования и сохранения INI-файлов любых кодировок.
     *
     * Инкапсулирует структуру INI-документа в памяти (внутреннее представление всегда UTF-8) с сохранением
     * исходного порядка секций, записей и комментариев. Автоматически распознаёт и декодирует системные и
     * пользовательские INI-файлы в кодировках UTF-8 (с BOM и без), UTF-16 LE/BE (с BOM и без),
     * UTF-32 LE/BE (с BOM), Windows-1251 и Latin-1.
     *
     * Обеспечивает O(1)-поиск секций и ключей, типобезопасное чтение/запись примитивов и сильную
     * гарантию сохранности данных при ошибке загрузки.
     *
     * **Политика потокобезопасности:**
     * Класс не содержит внутренних мьютексов. Параллельное чтение из нескольких потоков безопасно;
     * при конкурентной модификации синхронизацию выполняет вызывающий код.
     */
    class INIDocument
    {
    private:
        /**
         * @struct Entry
         * @brief Внутреннее представление одной пары `ключ = значение` с привязанными комментариями.
         */
        struct Entry
        {
            std::string              key;               ///< Исходное имя ключа (с оригинальным регистром).
            std::string              value;             ///< Декодированное строковое значение (UTF-8).
            bool                     wasQuoted = false; ///< Было ли значение заключено в кавычки в исходном файле.
            char                     quoteChar = '"';   ///< Символ кавычек (`'"'` или `'\''`).
            std::vector<std::string> leadingComments;   ///< Строки комментариев, расположенные непосредственно перед ключом.
            std::string              inlineComment;     ///< Комментарий в той же строке после значения (включая `#` или `;`).
        };

        /**
         * @struct Section
         * @brief Внутреннее представление одной секции `[SectionName]` и всех её записей.
         */
        struct Section
        {
            std::string                             name;            ///< Исходное имя секции (`""` для глобальной секции до первого `[...]`).
            std::vector<std::string>                leadingComments; ///< Комментарии непосредственно перед заголовком `[Section]`.
            std::string                             inlineComment;   ///< Комментарий в строке заголовка `[Section] ; comment`.
            std::vector<Entry>                      entries;         ///< Записи секции в порядке добавления/чтения.
            std::unordered_map<std::string, size_t> entryIndex;      ///< Индекс `нормализованный_ключ -> индекс в entries` для O(1)-поиска.
        };

        std::vector<Section>                    _sections;                             ///< Список секций в порядке следования в файле.
        std::unordered_map<std::string, size_t> _sectionIndex;                         ///< Индекс `нормализованная_секция -> индекс в _sections`.
        std::vector<std::string>                _trailingComments;                     ///< Комментарии в самом конце файла после последней записи.
        IniOptions                              _options;                              ///< Текущие параметры разбора и сериализации.
        std::string                             _filePath;                             ///< Последний путь файла, использованный в `LoadFromFile` / `SaveToFile`.
        IniEncoding                             _detectedEncoding = IniEncoding::Utf8; ///< Кодировка, определённая при последней загрузке.
        IniError                                _lastError;                            ///< Диагностика последней возникшей ошибки.
        bool                                    _dirty = false;                        ///< `true`, если данные изменялись с момента последней загрузки/сохранения.

    protected:
        ///////////////////////////////////////////////////////////////////////
        ///                     ВНУТРЕННИЕ ПОМОЩНИКИ                        ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Нормализует имя секции или ключа с учётом `_options.caseSensitive`.
         * @param [in] name Исходное имя.
         * @return Ключ для индексных хеш-таблиц (в нижнем регистре, если `caseSensitive == false`).
         * @throws std::bad_alloc При нехватке памяти для создания строки.
         */
        std::string NormalizeKey(std::string_view name) const;

        /**
         * @brief Перестраивает индекс `_sectionIndex` после удаления или вставки секции.
         * @throws std::bad_alloc При нехватке памяти для перестроения хеш-таблицы.
         */
        void RebuildSectionIndex();

        /**
         * @brief Перестраивает индекс `section.entryIndex` после удаления записи.
         * @param [in,out] section Целевая секция.
         * @throws std::bad_alloc При нехватке памяти для перестроения хеш-таблицы.
         */
        void RebuildEntryIndex(Section& section) const;

        /**
         * @brief Ищет секцию по имени за O(1) (только для чтения).
         * @param [in] sectionName Имя секции (`""` для глобальной).
         * @return Константный указатель на `Section` или `nullptr`, если секция не найдена.
         */
        const Section* FindSection(std::string_view sectionName) const;

        /**
         * @brief Ищет секцию по имени за O(1) (для модификации).
         * @param [in] sectionName Имя секции.
         * @return Указатель на `Section` или `nullptr`, если секция не найдена.
         */
        Section* FindSection(std::string_view sectionName);

        /**
         * @brief Возвращает существующую секцию или создаёт новую в конце документа.
         * @param [in] sectionName Имя секции (`""` размещается в начале документа).
         * @return Ссылка на найденную или созданную `Section`.
         * @throws std::bad_alloc При нехватке памяти.
         */
        Section& GetOrCreateSection(std::string_view sectionName);

        /**
         * @brief Ищет запись по имени секции и ключа за O(1) (только для чтения).
         * @param [in] sectionName Имя секции.
         * @param [in] key         Имя ключа.
         * @return Константный указатель на `Entry` или `nullptr`, если секция или ключ не найдены.
         */
        const Entry* FindEntry(std::string_view sectionName, std::string_view key) const;

        /**
         * @brief Ищет запись по имени секции и ключа за O(1) (для модификации).
         * @param [in] sectionName Имя секции.
         * @param [in] key         Имя ключа.
         * @return Указатель на `Entry` или `nullptr`, если секция или ключ не найдены.
         */
        Entry* FindEntry(std::string_view sectionName, std::string_view key);

        /**
         * @brief Форматирует строку комментария, добавляя префикс `_options.defaultCommentChar`, если его ещё нет.
         * @param [in] comment Исходный текст комментария.
         * @return Готовая строка комментария, начинающаяся с `#` или `;`.
         * @throws std::bad_alloc При нехватке памяти.
         */
        std::string FormatCommentLine(std::string_view comment) const;

        /**
         * @brief Сериализует значение записи с автоматическим экранированием и кавычками при необходимости.
         * @param [in] entry Запись для сериализации.
         * @return Строка значения, безопасная для записи в INI-файл.
         * @throws std::bad_alloc При нехватке памяти.
         */
        std::string FormatValue(const Entry& entry) const;

        /**
         * @brief Проверяет корректность имени секции или ключа согласно `_options.strictNames`.
         * @param [in] name      Проверяемое имя.
         * @param [in] isSection `true` для проверки имени секции, `false` для имени ключа.
         * @return `true`, если имя допустимо; `false` иначе.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool IsValidIdentifier(std::string_view name, bool isSection) const noexcept;

    public:
        ///////////////////////////////////////////////////////////////////////
        ///           КОНСТРУКТОРЫ, ДЕСТРУКТОР, КОПИРОВАНИЕ И MOVE          ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Создаёт пустой объект `INIDocument` с указанными настройками.
         * @param [in] options Параметры парсера и сериализатора (по умолчанию `IniOptions{}`).
         */
        explicit INIDocument(IniOptions options = IniOptions{});

        /**
         * @brief Создаёт `INIDocument` и сразу загружает конфигурацию из указанного файла.
         * @param [in] filePath Путь к INI-файлу (в кодировке UTF-8).
         * @param [in] options  Параметры парсера и сериализатора.
         * @note При ошибке чтения/разбора исключение не выбрасывается — проверьте `HasError()` / `LastError()`.
         * @throws std::bad_alloc При нехватке памяти.
         */
        explicit INIDocument(const std::string& filePath, IniOptions options = IniOptions{});

        /**
         * @brief Деструктор по умолчанию.
         */
        ~INIDocument() = default;

        /**
         * @brief Конструктор копирования по умолчанию.
         * @param [in] other Исходный документ для копирования.
         */
        INIDocument(const INIDocument& other) = default;

        /**
         * @brief Оператор копирующего присваивания по умолчанию.
         * @param [in] other Исходный документ для копирования.
         * @return Ссылка на текущий объект (`*this`).
         */
        INIDocument& operator=(const INIDocument& other) = default;

        /**
         * @brief Конструктор перемещения по умолчанию.
         * @param [in,out] other Исходный документ, ресурсы которого перемещаются.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        INIDocument(INIDocument&& other) noexcept = default;

        /**
         * @brief Оператор перемещающего присваивания по умолчанию.
         * @param [in,out] other Исходный документ, ресурсы которого перемещаются.
         * @return Ссылка на текущий объект (`*this`).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        INIDocument& operator=(INIDocument&& other) noexcept = default;


        ///////////////////////////////////////////////////////////////////////
        ///            НАСТРОЙКИ, СОСТОЯНИЕ И ДИАГНОСТИКА                   ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Возвращает текущие параметры парсера и сериализатора.
         * @return Константная ссылка на `IniOptions`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        const IniOptions& Options() const noexcept { return _options; }

        /**
         * @brief Обновляет параметры парсера и сериализатора (при смене `caseSensitive` перестраивает индексы).
         * @param [in] options Новые параметры `IniOptions`.
         * @throws std::bad_alloc При перестроении индексных карт.
         */
        void SetOptions(IniOptions options);

        /**
         * @brief Возвращает кодировку, определённую при последней успешной загрузке документа.
         * @return Значение `IniEncoding` (по умолчанию `IniEncoding::Utf8`).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        IniEncoding DetectedEncoding() const noexcept { return _detectedEncoding; }

        /**
         * @brief Возвращает информацию о последней ошибке чтения, парсинга или сохранения.
         * @return Константная ссылка на `IniError`.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        const IniError& LastError() const noexcept { return _lastError; }

        /**
         * @brief Проверяет, завершилась ли последняя операция с ошибкой.
         * @return `true`, если `LastError().code != IniErrorCode::None`; `false` иначе.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool HasError() const noexcept { return static_cast<bool>(_lastError); }

        /**
         * @brief Возвращает путь к файлу, с которым связан объект (после `LoadFromFile` / `SaveToFile`).
         * @return Константная ссылка на строку пути (пустая, если файл ещё не задавался).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        const std::string& FilePath() const noexcept { return _filePath; }

        /**
         * @brief Проверяет, изменялась ли конфигурация в памяти после последней загрузки или сохранения.
         * @return `true`, если есть несохранённые изменения; `false` иначе.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool IsDirty() const noexcept { return _dirty; }

        /**
         * @brief Проверяет, пуст ли документ (нет ни секций, ни хвостовых комментариев).
         * @return `true`, если документ пуст; `false` иначе.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        bool Empty() const noexcept { return _sections.empty() && _trailingComments.empty(); }

        /**
         * @brief Полностью очищает содержимое конфигурации в памяти (путь к файлу и настройки сохраняются).
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        void Clear() noexcept;


        ///////////////////////////////////////////////////////////////////////
        ///                     ЗАГРУЗКА И СОХРАНЕНИЕ                       ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Загружает и разбирает INI-файл с диска в любой поддерживаемой кодировке.
         *
         * Обладает сильной гарантией: при ошибке чтения или синтаксиса прежнее содержимое
         * в памяти остаётся нетронутым, а детали ошибки записываются в `LastError()`.
         * @param [in] filePath Путь к файлу (в кодировке UTF-8).
         * @return `true` при успешной загрузке и разборе; `false` при ошибке.
         * @throws std::bad_alloc При нехватке памяти.
         */
        bool LoadFromFile(const std::string& filePath);

        /**
         * @brief Загружает и разбирает INI-данные из сырого буфера байтов с автоопределением кодировки.
         *
         * Автоматически определяет и декодирует UTF-8 (с BOM и без), UTF-16 LE/BE (с BOM и без),
         * UTF-32 LE/BE (с BOM), а для невалидных UTF-8 последовательностей применяет `_options.fallbackEncoding`
         * (по умолчанию Windows-1251). Поддерживает переводы строк `\r\n`, `\n` и `\r`, а также маркер конца файла `0x1A`.
         * @param [in] content Сырое содержимое INI-файла.
         * @return `true` при успешном разборе; `false` при ошибке (подробности в `LastError()`).
         * @throws std::bad_alloc При нехватке памяти.
         */
        bool LoadFromString(std::string_view content);

        /**
         * @brief Загружает и разбирает INI-данные из входного потока `std::istream`.
         * @param [in,out] stream Входной поток (рекомендуется открывать в бинарном режиме `std::ios::binary`).
         * @return `true` при успешной загрузке и разборе; `false` при ошибке чтения или синтаксиса.
         * @throws std::bad_alloc При нехватке памяти.
         */
        bool LoadFromStream(std::istream& stream);

        /**
         * @brief Сохраняет конфигурацию в ранее запомненный файл (`FilePath()`).
         * @return `true` при успешной записи; `false`, если путь не задан или произошла ошибка записи.
         * @throws std::bad_alloc При нехватке памяти для буфера сериализации.
         */
        bool Save();

        /**
         * @brief Сохраняет конфигурацию в указанный файл и запоминает `filePath` как текущий путь.
         *
         * При `_options.atomicSave == true` сначала записывает данные во временный файл `.tmp`,
         * а затем атомарно заменяет целевой файл. Кодировка записи определяется `_options.saveEncoding`.
         * @param [in] filePath Путь к целевому файлу (в кодировке UTF-8).
         * @return `true` при успешной записи; `false` при ошибке (детали в `LastError()`).
         * @throws std::bad_alloc При нехватке памяти.
         */
        bool SaveToFile(const std::string& filePath);

        /**
         * @brief Сериализует текущую конфигурацию (с порядком и комментариями) в строку в кодировке UTF-8.
         * @return Сформированный текст INI-файла в UTF-8.
         * @throws std::bad_alloc При нехватке памяти.
         */
        std::string SaveToString() const;

        /**
         * @brief Записывает сериализованную конфигурацию в выходной поток `std::ostream` с учётом `_options.saveEncoding`.
         * @param [in,out] stream Выходной поток.
         * @return `true`, если запись прошла без ошибок потока; `false` иначе.
         * @throws std::bad_alloc При нехватке памяти.
         */
        bool SaveToStream(std::ostream& stream);


        ///////////////////////////////////////////////////////////////////////
        ///       ЧТЕНИЕ ЗНАЧЕНИЙ (TRYGET И GET СО ЗНАЧЕНИЕМ ПО УМОЛЧАНИЮ)  ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Пытается прочитать строковое значение ключа.
         * @param [in]  section  Имя секции (`""` для глобальной секции).
         * @param [in]  key      Имя ключа.
         * @param [out] outValue Сюда записывается значение при успехе (UTF-8).
         * @return `true`, если ключ найден; `false` иначе.
         * @throws std::bad_alloc При нехватке памяти для копирования строки.
         */
        bool TryGetString(std::string_view section, std::string_view key, std::string& outValue) const;

        /**
         * @brief Возвращает строковое значение ключа или `defaultValue`, если ключ не найден.
         * @param [in] section      Имя секции.
         * @param [in] key          Имя ключа.
         * @param [in] defaultValue Значение по умолчанию.
         * @return Прочитанная строка (UTF-8) или `defaultValue`.
         * @throws std::bad_alloc При нехватке памяти.
         */
        std::string GetString(std::string_view section, std::string_view key, std::string_view defaultValue = "") const;

        /**
         * @brief Пытается прочитать знаковое десятичное целое (`int64_t`).
         * @param [in]  section  Имя секции.
         * @param [in]  key      Имя ключа.
         * @param [out] outValue Результирующее число (изменяется только при успехе).
         * @return `true`, если ключ найден и содержит корректное целое число; `false` иначе.
         */
        bool TryGetInt(std::string_view section, std::string_view key, int64_t& outValue) const;

        /**
         * @brief Возвращает знаковое десятичное целое (`int64_t`) или `defaultValue`.
         * @param [in] section      Имя секции.
         * @param [in] key          Имя ключа.
         * @param [in] defaultValue Значение по умолчанию.
         * @return Разобранное число или `defaultValue`.
         */
        int64_t GetInt(std::string_view section, std::string_view key, int64_t defaultValue = 0) const;

        /**
         * @brief Пытается прочитать беззнаковое десятичное целое (`uint64_t`).
         * @param [in]  section  Имя секции.
         * @param [in]  key      Имя ключа.
         * @param [out] outValue Результирующее число (изменяется только при успехе).
         * @return `true`, если ключ найден и содержит корректное беззнаковое целое; `false` иначе.
         */
        bool TryGetUInt(std::string_view section, std::string_view key, uint64_t& outValue) const;

        /**
         * @brief Возвращает беззнаковое десятичное целое (`uint64_t`) или `defaultValue`.
         * @param [in] section      Имя секции.
         * @param [in] key          Имя ключа.
         * @param [in] defaultValue Значение по умолчанию.
         * @return Разобранное число или `defaultValue`.
         */
        uint64_t GetUInt(std::string_view section, std::string_view key, uint64_t defaultValue = 0) const;

        /**
         * @brief Пытается прочитать шестнадцатеричное беззнаковое число (`uint64_t`, например `0x1A2B`).
         * @param [in]  section       Имя секции.
         * @param [in]  key           Имя ключа.
         * @param [out] outValue      Результирующее число (изменяется только при успехе).
         * @param [in]  requirePrefix Если `true` (по умолчанию) — обязателен префикс `0x`/`0X`.
         * @return `true`, если ключ найден и содержит корректное hex-число; `false` иначе.
         */
        bool TryGetHex(std::string_view section, std::string_view key, uint64_t& outValue, bool requirePrefix = true) const;

        /**
         * @brief Возвращает шестнадцатеричное число (`uint64_t`) или `defaultValue`.
         * @param [in] section       Имя секции.
         * @param [in] key           Имя ключа.
         * @param [in] defaultValue  Значение по умолчанию.
         * @param [in] requirePrefix Требовать ли префикс `0x`/`0X`.
         * @return Разобранное число или `defaultValue`.
         */
        uint64_t GetHex(std::string_view section, std::string_view key, uint64_t defaultValue = 0, bool requirePrefix = true) const;

        /**
         * @brief Пытается прочитать число с плавающей точкой (`double`) независимо от локали процесса (разделитель `.`).
         * @param [in]  section  Имя секции.
         * @param [in]  key      Имя ключа.
         * @param [out] outValue Результирующее конечное число (NaN/Inf отклоняются).
         * @return `true` при успехе; `false` при отсутствии ключа или неверном формате.
         */
        bool TryGetDouble(std::string_view section, std::string_view key, double& outValue) const;

        /**
         * @brief Возвращает число с плавающей точкой (`double`) или `defaultValue`.
         * @param [in] section      Имя секции.
         * @param [in] key          Имя ключа.
         * @param [in] defaultValue Значение по умолчанию.
         * @return Разобранное число или `defaultValue`.
         */
        double GetDouble(std::string_view section, std::string_view key, double defaultValue = 0.0) const;

        /**
         * @brief Пытается прочитать логическое значение (`true/false`, `yes/no`, `on/off`, `1/0`, без учёта регистра).
         * @param [in]  section  Имя секции.
         * @param [in]  key      Имя ключа.
         * @param [out] outValue Результирующее логическое значение.
         * @return `true` при успехе; `false` при отсутствии ключа или нераспознанной строке.
         */
        bool TryGetBool(std::string_view section, std::string_view key, bool& outValue) const;

        /**
         * @brief Возвращает логическое значение (`bool`) или `defaultValue`.
         * @param [in] section      Имя секции.
         * @param [in] key          Имя ключа.
         * @param [in] defaultValue Значение по умолчанию.
         * @return Разобранное значение или `defaultValue`.
         */
        bool GetBool(std::string_view section, std::string_view key, bool defaultValue = false) const;


        ///////////////////////////////////////////////////////////////////////
        ///                  ЗАПИСЬ И МОДИФИКАЦИЯ ЗНАЧЕНИЙ                  ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Устанавливает строковое значение ключа (при отсутствии секции или ключа создаёт их).
         * @param [in] section       Имя секции (`""` для глобальной секции).
         * @param [in] key           Имя ключа.
         * @param [in] value         Новое строковое значение (UTF-8).
         * @param [in] inlineComment Опциональный комментарий в конце строки (`std::nullopt` сохраняет прежний; `""` удаляет).
         * @return `true` при успехе; `false`, если имя секции или ключа невалидно (код в `LastError()`).
         * @throws std::bad_alloc При нехватке памяти.
         */
        bool SetString(std::string_view section, std::string_view key, std::string_view value, std::optional<std::string_view> inlineComment = std::nullopt);

        /**
         * @brief Устанавливает знаковое десятичное целое (`int64_t`).
         * @param [in] section       Имя секции.
         * @param [in] key           Имя ключа.
         * @param [in] value         Числовое значение.
         * @param [in] inlineComment Опциональный строчный комментарий.
         * @return `true` при успехе; `false` при невалидном имени секции/ключа.
         * @throws std::bad_alloc При нехватке памяти.
         */
        bool SetInt(std::string_view section, std::string_view key, int64_t value, std::optional<std::string_view> inlineComment = std::nullopt);

        /**
         * @brief Устанавливает беззнаковое десятичное целое (`uint64_t`).
         * @param [in] section       Имя секции.
         * @param [in] key           Имя ключа.
         * @param [in] value         Числовое значение.
         * @param [in] inlineComment Опциональный строчный комментарий.
         * @return `true` при успехе; `false` при невалидном имени секции/ключа.
         * @throws std::bad_alloc При нехватке памяти.
         */
        bool SetUInt(std::string_view section, std::string_view key, uint64_t value, std::optional<std::string_view> inlineComment = std::nullopt);

        /**
         * @brief Устанавливает беззнаковое число в шестнадцатеричном формате (`0x...`).
         * @param [in] section       Имя секции.
         * @param [in] key           Имя ключа.
         * @param [in] value         Числовое значение.
         * @param [in] uppercase     Если `true` — использует заглавные буквы `0xABCD`; иначе `0xabcd`.
         * @param [in] minDigits     Минимальное число hex-цифр после `0x` с дополнением нулями слева (например, `8` -> `0x000000FF`).
         * @param [in] inlineComment Опциональный строчный комментарий.
         * @return `true` при успехе; `false` при невалидном имени секции/ключа.
         * @throws std::bad_alloc При нехватке памяти.
         */
        bool SetHex(std::string_view section, std::string_view key, uint64_t value, bool uppercase = true, size_t minDigits = 1, std::optional<std::string_view> inlineComment = std::nullopt);

        /**
         * @brief Устанавливает число с плавающей точкой (`double`) в локально-независимом формате (с точкой `.`).
         * @param [in] section       Имя секции.
         * @param [in] key           Имя ключа.
         * @param [in] value         Конечное число с плавающей точкой (NaN/Inf отклоняются).
         * @param [in] inlineComment Опциональный строчный комментарий.
         * @return `true` при успехе; `false` при невалидном имени или нечисловом значении (`NaN`/`Inf`).
         * @throws std::bad_alloc При нехватке памяти.
         */
        bool SetDouble(std::string_view section, std::string_view key, double value, std::optional<std::string_view> inlineComment = std::nullopt);

        /**
         * @brief Устанавливает логическое значение (`true` или `false`).
         * @param [in] section       Имя секции.
         * @param [in] key           Имя ключа.
         * @param [in] value         Логическое значение.
         * @param [in] inlineComment Опциональный строчный комментарий.
         * @return `true` при успехе; `false` при невалидном имени секции/ключа.
         * @throws std::bad_alloc При нехватке памяти.
         */
        bool SetBool(std::string_view section, std::string_view key, bool value, std::optional<std::string_view> inlineComment = std::nullopt);


        ///////////////////////////////////////////////////////////////////////
        ///           УПРАВЛЕНИЕ СЕКЦИЯМИ, КЛЮЧАМИ И КОММЕНТАРИЯМИ          ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Проверяет наличие секции за O(1).
         * @param [in] section Имя секции.
         * @return `true`, если секция существует; `false` иначе.
         */
        bool HasSection(std::string_view section) const;

        /**
         * @brief Проверяет наличие ключа в указанной секции за O(1).
         * @param [in] section Имя секции.
         * @param [in] key     Имя ключа.
         * @return `true`, если секция и ключ существуют; `false` иначе.
         */
        bool HasKey(std::string_view section, std::string_view key) const;

        /**
         * @brief Удаляет ключ из указанной секции.
         * @param [in] section Имя секции.
         * @param [in] key     Имя удаляемого ключа.
         * @return `true`, если ключ существовал и был удалён; `false` иначе.
         * @throws std::bad_alloc При перестроении индекса ключей.
         */
        bool RemoveKey(std::string_view section, std::string_view key);

        /**
         * @brief Удаляет секцию целиком вместе со всеми её ключами и комментариями.
         * @param [in] section Имя удаляемой секции.
         * @return `true`, если секция существовала и была удалена; `false` иначе.
         * @throws std::bad_alloc При перестроении индекса секций.
         */
        bool RemoveSection(std::string_view section);

        /**
         * @brief Возвращает список имён всех секций в порядке их следования в документе.
         * @return Вектор имён секций (глобальная секция представлена строкой `""`).
         * @throws std::bad_alloc При нехватке памяти.
         */
        std::vector<std::string> GetSections() const;

        /**
         * @brief Возвращает список имён всех ключей указанной секции в порядке их следования.
         * @param [in] section Имя секции.
         * @return Вектор имён ключей (пустой вектор, если секция не найдена).
         * @throws std::bad_alloc При нехватке памяти.
         */
        std::vector<std::string> GetKeys(std::string_view section) const;

        /**
         * @brief Возвращает количество секций в документе.
         * @return Число секций.
         * @note Гарантированно не выбрасывает исключений (`noexcept`).
         */
        size_t SectionCount() const noexcept { return _sections.size(); }

        /**
         * @brief Возвращает количество ключей в указанной секции.
         * @param [in] section Имя секции.
         * @return Число ключей (`0`, если секция отсутствует).
         */
        size_t KeyCount(std::string_view section) const;

        /**
         * @brief Задаёт блочный комментарий непосредственно перед заголовком секции (создаёт секцию при её отсутствии).
         * @param [in] section  Имя секции.
         * @param [in] comments Список строк комментария (префикс `;`/`#` добавляется автоматически при его отсутствии).
         * @return `true` при успехе; `false` при невалидном имени секции.
         * @throws std::bad_alloc При нехватке памяти.
         */
        bool SetSectionComments(std::string_view section, const std::vector<std::string>& comments);

        /**
         * @brief Задаёт блочный комментарий непосредственно перед указанным ключом.
         * @param [in] section  Имя секции.
         * @param [in] key      Имя существующего ключа.
         * @param [in] comments Список строк комментария.
         * @return `true`, если ключ найден и комментарий обновлён; `false` иначе.
         * @throws std::bad_alloc При нехватке памяти.
         */
        bool SetKeyComments(std::string_view section, std::string_view key, const std::vector<std::string>& comments);

        /**
         * @brief Задаёт комментарий в конце файла (после всех секций).
         * @param [in] comments Список строк комментария.
         * @throws std::bad_alloc При нехватке памяти.
         */
        void SetTrailingComments(const std::vector<std::string>& comments);


        ///////////////////////////////////////////////////////////////////////
        ///                         ОТЛАДОЧНЫЙ ДАМП                         ///
        ///////////////////////////////////////////////////////////////////////

        /**
         * @brief Формирует подробный текстовый дамп состояния, всех настроек `IniOptions`, секций, ключей и комментариев.
         * @return Строка с полным диагностическим дампом документа.
         * @throws std::bad_alloc При нехватке памяти.
         */
        std::string Dump() const;
    };
}

/*
================================================================================
  README: РУКОВОДСТВО ПО ИСПОЛЬЗОВАНИЮ other::config::INIDocument
================================================================================

1. ЧТЕНИЕ INI-ФАЙЛА И РАЗБОР ЗНАЧЕНИЙ
--------------------------------------------------------------------------------
  `INIDocument` автоматически определяет кодировку (UTF-8, UTF-8 BOM,
  UTF-16 LE/BE с BOM и без BOM, UTF-32 LE/BE, Windows-1251, Latin-1) и
  переводит текст во внутреннее представление UTF-8.

  Пример чтения с проверкой ошибок:

    #include "INIDocument.h"
    #include <iostream>

    void ReadConfigExample()
    {
        using namespace other::config;

        INIDocument ini;
        if (!ini.LoadFromFile("config.ini"))
        {
            const IniError& err = ini.LastError();
            std::cerr << "Ошибка загрузки INI (строка " << err.line << "): "
                      << err.message << '\n';
            return;
        }

        // Чтение со значением по умолчанию (безопасно, если ключа нет):
        std::string host = ini.GetString("Network", "Host", "127.0.0.1");
        int64_t     port = ini.GetInt("Network", "Port", 8080);
        bool        tls  = ini.GetBool("Network", "UseTLS", false);
        double      rate = ini.GetDouble("Limits", "Rate", 1.0);
        uint64_t    mask = ini.GetHex("Flags", "Mask", 0xFF);

        // Строгое чтение (проверка, что ключ существует и формат корректен):
        int64_t workers = 0;
        if (ini.TryGetInt("Server", "Workers", workers))
        {
            std::cout << "Workers = " << workers << '\n';
        }

        // Ключи без секции (глобальная секция) читаются через пустое имя "":
        std::string appName = ini.GetString("", "AppName", "DefaultApp");
    }

  Также можно загружать из строки или потока:
    ini.LoadFromString("[Net]\nPort = 9000\n");
    ini.LoadFromStream(std::cin);


2. ЗАПИСЬ, КОММЕНТАРИИ И СОХРАНЕНИЕ В ФАЙЛ
--------------------------------------------------------------------------------
  Все методы Set* сохраняют порядок уже существующих секций и ключей, а при
  обновлении значения по умолчанию оставляют прежний строчный комментарий.

  Пример создания и сохранения:

    void WriteConfigExample()
    {
        using namespace other::config;

        IniOptions opts;
        opts.saveEncoding = IniEncoding::Utf8; // или Auto (кодировка исходного файла)
        opts.lineEnding   = "\r\n";            // CRLF для Windows или "\n" для Linux
        opts.atomicSave   = true;              // запись через .tmp с защитой от сбоя

        INIDocument ini(opts);

        ini.SetSectionComments("Database", { "Настройки подключения к БД" });
        ini.SetString("Database", "Host", "localhost", "основной узел");
        ini.SetInt("Database", "Port", 5432);
        ini.SetBool("Database", "EnablePool", true);
        ini.SetHex("Database", "Flags", 0xCAFE, true, 4);
        ini.SetKeyComments("Database", "Port", { "Порт PostgreSQL по умолчанию" });

        ini.SetTrailingComments({ "Конец конфигурационного файла" });

        if (!ini.SaveToFile("app.ini"))
        {
            std::cerr << "Ошибка сохранения: " << ini.LastError().message << '\n';
        }

        // Если файл уже открывался через LoadFromFile/SaveToFile, можно вызвать:
        // ini.Save();
    }


3. РАБОТА С СИСТЕМНЫМИ WINDOWS INI / INF-ФАЙЛАМИ
--------------------------------------------------------------------------------
  Для системных файлов Windows с ключами без '=' (например, секции списков
  в .inf) включите `allowValuelessKeys = true`:

    other::config::IniOptions sysOpts;
    sysOpts.allowValuelessKeys = true;
    sysOpts.saveEncoding       = other::config::IniEncoding::Auto; // сохранить как UTF-16 LE

    other::config::INIDocument sysIni("WmiApRpl.ini", sysOpts);
    if (!sysIni.HasError())
    {
        std::cout << sysIni.Dump();
    }


4. ЗАПИСЬ И ЧТЕНИЕ ЧЕРЕЗ МАССИВ СТРУКТУР (СЕКЦИЯ + КЛЮЧ + ЗНАЧЕНИЕ)
--------------------------------------------------------------------------------
  Частый сценарий — хранить параметры в плоском массиве/векторе структур
  и синхронизировать его с `INIDocument`.

  struct IniRecord
  {
      std::string section;
      std::string key;
      std::string value;
  };

  // А) Запись массива структур в INIDocument и сохранение на диск:
  bool SaveRecordsToIni(const std::vector<IniRecord>& records,
                        const std::string& filePath)
  {
      other::config::INIDocument ini;

      for (const IniRecord& rec : records)
      {
          if (!ini.SetString(rec.section, rec.key, rec.value))
          {
              return false; // ошибка валидации имени секции или ключа
          }
      }

      return ini.SaveToFile(filePath);
  }

  // Б) Чтение всего INI-файла в массив структур (с сохранением исходного порядка):
  bool LoadRecordsFromIni(const std::string& filePath,
                          std::vector<IniRecord>& outRecords)
  {
      outRecords.clear();

      other::config::INIDocument ini;
      if (!ini.LoadFromFile(filePath))
          return false;

      for (const std::string& section : ini.GetSections())
      {
          for (const std::string& key : ini.GetKeys(section))
          {
              outRecords.push_back(IniRecord{
                  section,
                  key,
                  ini.GetString(section, key)
              });
          }
      }

      return true;
  }

  Пример вызова:

    std::vector<IniRecord> rows = {
        { "",        "AppName", "MyService" },
        { "Network", "Host",    "0.0.0.0"   },
        { "Network", "Port",    "9090"      },
        { "Logging", "Level",   "Info"      }
    };
    SaveRecordsToIni(rows, "service.ini");

    std::vector<IniRecord> loaded;
    if (LoadRecordsFromIni("service.ini", loaded))
    {
        for (const auto& r : loaded)
            std::cout << "[" << r.section << "] " << r.key << " = " << r.value << '\n';
    }


5. УПРАВЛЕНИЕ СТРУКТУРОЙ И ОТЛАДКА
--------------------------------------------------------------------------------
  - ini.HasSection("Network")           // проверка секции за O(1)
  - ini.HasKey("Network", "Port")       // проверка ключа за O(1)
  - ini.RemoveKey("Network", "OldKey")  // удаление ключа
  - ini.RemoveSection("Deprecated")     // удаление секции целиком
  - ini.IsDirty()                       // есть ли несохранённые изменения
  - ini.DetectedEncoding()              // определённая при загрузке кодировка
  - ini.Dump()                          // полный дамп состояния, опций и данных
================================================================================
*/

#endif // LIBOTHER_INI_DOCUMENT_H
