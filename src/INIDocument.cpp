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

#include "INIDocument.h"


namespace other::config
{
    namespace
    {
        // Таблица отображения верхних 128 байтов (0x80..0xFF) кодировки Windows-1251 (CP1251) в кодовые точки Unicode.
        constexpr std::array<uint16_t, 128> kCp1251ToUnicode =
        {
            0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021, // 0x80..0x87
            0x20AC, 0x2030, 0x0409, 0x2039, 0x040A, 0x040C, 0x040B, 0x040F, // 0x88..0x8F
            0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, // 0x90..0x97
            0x003F, 0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F, // 0x98..0x9F
            0x00A0, 0x040E, 0x045E, 0x0408, 0x00A4, 0x0490, 0x00A6, 0x00A7, // 0xA0..0xA7
            0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407, // 0xA8..0xAF
            0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7, // 0xB0..0xB7
            0x0451, 0x2116, 0x0454, 0x00BB, 0x0458, 0x0405, 0x0455, 0x0457, // 0xB8..0xBF
            0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417, // 0xC0..0xC7 (А..З)
            0x0418, 0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F, // 0xC8..0xCF (И..П)
            0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427, // 0xD0..0xD7 (Р..Ч)
            0x0428, 0x0429, 0x042A, 0x042B, 0x042C, 0x042D, 0x042E, 0x042F, // 0xD8..0xDF (Ш..Я)
            0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437, // 0xE0..0xE7 (а..з)
            0x0438, 0x0439, 0x043A, 0x043B, 0x043C, 0x043D, 0x043E, 0x043F, // 0xE8..0xEF (и..п)
            0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447, // 0xF0..0xF7 (р..ч)
            0x0448, 0x0449, 0x044A, 0x044B, 0x044C, 0x044D, 0x044E, 0x044F  // 0xF8..0xFF (ш..я)
        };

        // Безопасно переводит ASCII-символ в нижний регистр без UB для отрицательных char.
        char AsciiToLower(char c) noexcept
        {
            if (c >= 'A' && c <= 'Z')
                return static_cast<char>(c - 'A' + 'a');
            return c;
        }

        // Проверяет, является ли символ горизонтальным пробельным символом INI (SPACE, TAB, VT, FF).
        bool IsSpaceOrTab(char c) noexcept
        {
            return c == ' ' || c == '\t' || c == '\v' || c == '\f';
        }

        // Удаляет ведущие и замыкающие пробельные символы из std::string_view.
        std::string_view Trim(std::string_view sv) noexcept
        {
            while (!sv.empty() && IsSpaceOrTab(sv.front()))
                sv.remove_prefix(1);
            while (!sv.empty() && IsSpaceOrTab(sv.back()))
                sv.remove_suffix(1);
            return sv;
        }

        // Проверяет допустимость символа имени в строгом режиме [A-Za-z0-9_].
        bool IsStrictNameChar(char c) noexcept
        {
            return (c >= 'a' && c <= 'z') ||
                   (c >= 'A' && c <= 'Z') ||
                   (c >= '0' && c <= '9') ||
                   (c == '_');
        }

        // Разбирает фиксированный блок hex-цифр в беззнаковый целочисленный тип T.
        template <typename T>
        bool ParseHexExact(std::string_view sv, T& out) noexcept
        {
            if (sv.empty())
                return false;

            T value = 0;
            const char* first = sv.data();
            const char* last  = sv.data() + sv.size();
            const auto [ptr, ec] = std::from_chars(first, last, value, 16);
            if (ec != std::errc{} || ptr != last)
                return false;

            out = value;
            return true;
        }

        // Возвращает строковое представление кодировки TextEncoding для отладочного дампа.
        const char* EncodingToString(IniEncoding enc) noexcept
        {
            switch (enc)
            {
                case IniEncoding::Auto:        return "Auto";
                case IniEncoding::Utf8:        return "Utf8";
                case IniEncoding::Utf8Bom:     return "Utf8Bom";
                case IniEncoding::Utf16Le:     return "Utf16Le";
                case IniEncoding::Utf16Be:     return "Utf16Be";
                case IniEncoding::Utf32Le:     return "Utf32Le";
                case IniEncoding::Utf32Be:     return "Utf32Be";
                case IniEncoding::Windows1251: return "Windows1251";
                case IniEncoding::Latin1:      return "Latin1";
            }
            return "Unknown";
        }

        // Возвращает строковое представление кода ошибки IniErrorCode для отладочного дампа.
        const char* ErrorCodeToString(IniErrorCode code) noexcept
        {
            switch (code)
            {
                case IniErrorCode::None:                 return "None";
                case IniErrorCode::FileOpenFailed:       return "FileOpenFailed";
                case IniErrorCode::FileReadFailed:       return "FileReadFailed";
                case IniErrorCode::FileWriteFailed:      return "FileWriteFailed";
                case IniErrorCode::InvalidSectionSyntax: return "InvalidSectionSyntax";
                case IniErrorCode::InvalidName:          return "InvalidName";
                case IniErrorCode::MissingDelimiter:     return "MissingDelimiter";
                case IniErrorCode::EntryWithoutSection:  return "EntryWithoutSection";
                case IniErrorCode::UnterminatedQuote:    return "UnterminatedQuote";
                case IniErrorCode::InvalidTrailingChars: return "InvalidTrailingChars";
            }
            return "Unknown";
        }

        // Преобразует UTF-8 строку пути в std::filesystem::path (корректно работает на Windows и Linux в C++20).
        std::filesystem::path MakeFsPath(const std::string& utf8Path)
        {
            // Конструктор от std::u8string гарантирует трактовку пути как UTF-8 на всех платформах.
            std::u8string u8(utf8Path.size(), u8'\0');
            for (size_t i = 0; i < utf8Path.size(); ++i)
                u8[i] = static_cast<char8_t>(static_cast<unsigned char>(utf8Path[i]));
            return std::filesystem::path(u8);
        }

        // Проверяет, совпадают ли две ASCII-строки без учёта регистра.
        bool AsciiEqualsIgnoreCase(std::string_view a, std::string_view b) noexcept
        {
            if (a.size() != b.size())
                return false;
            for (size_t i = 0; i < a.size(); ++i)
            {
                if (AsciiToLower(a[i]) != AsciiToLower(b[i]))
                    return false;
            }
            return true;
        }

        // Извлекает следующую строку из текстового буфера, корректно обрабатывая \r\n, \n и \r.
        bool NextLine(std::string_view content, size_t& pos, std::string_view& outLine) noexcept
        {
            if (pos >= content.size())
                return false;

            const size_t start = pos;
            while (pos < content.size() && content[pos] != '\n' && content[pos] != '\r')
                ++pos;

            outLine = content.substr(start, pos - start);

            if (pos < content.size())
            {
                if (content[pos] == '\r')
                {
                    ++pos;
                    if (pos < content.size() && content[pos] == '\n')
                        ++pos;
                }
                else if (content[pos] == '\n')
                {
                    ++pos;
                }
            }

            return true;
        }
    } // anonymous namespace


    ///////////////////////////////////////////////////////////////////////////
    ///                  ВНУТРЕННИЕ ПОМОЩНИКИ INIDocument                   ///
    ///////////////////////////////////////////////////////////////////////////

    // Нормализует имя секции или ключа с учётом политики чувствительности к регистру.
    std::string INIDocument::NormalizeKey(std::string_view name) const
    {
        std::string result(name);
        if (!_options.caseSensitive)
        {
            for (char& c : result)
                c = AsciiToLower(c);
        }
        return result;
    }

    // Перестраивает хеш-индекс секций после структурных изменений.
    void INIDocument::RebuildSectionIndex()
    {
        _sectionIndex.clear();
        _sectionIndex.reserve(_sections.size());

        for (size_t i = 0; i < _sections.size(); ++i)
            _sectionIndex[NormalizeKey(_sections[i].name)] = i;
    }

    // Перестраивает хеш-индекс записей внутри указанной секции.
    void INIDocument::RebuildEntryIndex(Section& section) const
    {
        section.entryIndex.clear();
        section.entryIndex.reserve(section.entries.size());

        for (size_t i = 0; i < section.entries.size(); ++i)
            section.entryIndex[NormalizeKey(section.entries[i].key)] = i;
    }

    // Ищет секцию по имени за O(1) (версия только для чтения).
    const INIDocument::Section* INIDocument::FindSection(std::string_view sectionName) const
    {
        const auto it = _sectionIndex.find(NormalizeKey(sectionName));
        if (it == _sectionIndex.end())
            return nullptr;
        return &_sections[it->second];
    }

    // Ищет секцию по имени за O(1) (версия для модификации).
    INIDocument::Section* INIDocument::FindSection(std::string_view sectionName)
    {
        const auto it = _sectionIndex.find(NormalizeKey(sectionName));
        if (it == _sectionIndex.end())
            return nullptr;
        return &_sections[it->second];
    }

    // Возвращает существующую секцию или создаёт новую.
    INIDocument::Section& INIDocument::GetOrCreateSection(std::string_view sectionName)
    {
        const std::string norm = NormalizeKey(sectionName);
        if (const auto it = _sectionIndex.find(norm); it != _sectionIndex.end())
            return _sections[it->second];

        const size_t newIndex = _sections.size();
        Section sec;
        sec.name = std::string(sectionName);

        // Глобальную безымянную секцию "" всегда держим в самом начале документа.
        if (sectionName.empty() && !_sections.empty())
        {
            _sections.insert(_sections.begin(), std::move(sec));
            RebuildSectionIndex();
            return _sections.front();
        }

        _sections.push_back(std::move(sec));
        _sectionIndex[norm] = newIndex;
        return _sections.back();
    }

    // Ищет запись по имени секции и ключа за O(1) (только для чтения).
    const INIDocument::Entry* INIDocument::FindEntry(std::string_view sectionName, std::string_view key) const
    {
        const Section* sec = FindSection(sectionName);
        if (!sec)
            return nullptr;

        const auto it = sec->entryIndex.find(NormalizeKey(key));
        if (it == sec->entryIndex.end())
            return nullptr;
        return &sec->entries[it->second];
    }

    // Ищет запись по имени секции и ключа за O(1) (для модификации).
    INIDocument::Entry* INIDocument::FindEntry(std::string_view sectionName, std::string_view key)
    {
        Section* sec = FindSection(sectionName);
        if (!sec)
            return nullptr;

        const auto it = sec->entryIndex.find(NormalizeKey(key));
        if (it == sec->entryIndex.end())
            return nullptr;
        return &sec->entries[it->second];
    }

    // Гарантирует наличие префикса комментария (';' или '#') в начале строки комментария.
    std::string INIDocument::FormatCommentLine(std::string_view comment) const
    {
        const std::string_view trimmed = Trim(comment);
        if (trimmed.empty())
            return std::string(1, _options.defaultCommentChar);

        if (trimmed.front() == '#' || trimmed.front() == ';')
            return std::string(trimmed);

        std::string formatted;
        formatted.reserve(trimmed.size() + 2U);
        formatted.push_back(_options.defaultCommentChar);
        formatted.push_back(' ');
        formatted.append(trimmed);
        return formatted;
    }

    // Сериализует значение записи, автоматически добавляя кавычки и экранирование при необходимости.
    std::string INIDocument::FormatValue(const Entry& entry) const
    {
        const std::string& val = entry.value;
        bool needQuotes = entry.wasQuoted;

        if (!needQuotes && !val.empty())
        {
            // Ведущие/замыкающие пробелы требуют кавычек, иначе они обрежутся при повторном чтении.
            if (IsSpaceOrTab(val.front()) || IsSpaceOrTab(val.back()))
            {
                needQuotes = true;
            }
            else
            {
                for (size_t i = 0; i < val.size(); ++i)
                {
                    const char c = val[i];
                    if (c == '\n' || c == '\r' || c == '\t')
                    {
                        needQuotes = true;
                        break;
                    }

                    // Если включены строчные комментарии, пробел + '#' или ';' внутри значения нужно защитить кавычками.
                    if (_options.allowInlineComments && (c == '#' || c == ';') && (i == 0 || IsSpaceOrTab(val[i - 1])))
                    {
                        needQuotes = true;
                        break;
                    }
                }
            }
        }

        if (!needQuotes)
            return val;

        const char q = (entry.quoteChar == '\'') ? '\'' : '"';
        std::string out;
        out.reserve(val.size() + 4U);
        out.push_back(q);

        for (char c : val)
        {
            if (_options.processEscapes)
            {
                switch (c)
                {
                    case '\\': out.append("\\\\"); break;
                    case '\n': out.append("\\n");  break;
                    case '\r': out.append("\\r");  break;
                    case '\t': out.append("\\t");  break;
                    default:
                        if (c == q)
                        {
                            out.push_back('\\');
                            out.push_back(q);
                        }
                        else
                        {
                            out.push_back(c);
                        }
                        break;
                }
            }
            else
            {
                // Без processEscapes обратные слеши в путях Windows не удваиваем.
                out.push_back(c);
            }
        }

        out.push_back(q);
        return out;
    }

    // Проверяет корректность имени секции или ключа согласно текущей политике strictNames.
    bool INIDocument::IsValidIdentifier(std::string_view name, bool isSection) const noexcept
    {
        // Для глобальной секции допускается пустое имя при включённой опции.
        if (isSection && name.empty())
            return _options.allowGlobalSection;

        if (name.empty())
            return false;

        if (_options.strictNames)
        {
            for (char c : name)
            {
                if (!IsStrictNameChar(c))
                    return false;
            }
            return true;
        }

        // Расширенный режим (совместим с системными INI Windows/Linux):
        // запрещаем управляющие символы, '['/']' в имени секции и '=' в имени ключа.
        for (char c : name)
        {
            const unsigned char uc = static_cast<unsigned char>(c);
            if (uc < 0x20U || uc == 0x7FU)
                return false;

            if (isSection && (c == '[' || c == ']'))
                return false;

            if (!isSection && c == '=')
                return false;
        }
        return true;
    }


    ///////////////////////////////////////////////////////////////////////////
    ///                  КОНСТРУКТОРЫ И НАСТРОЙКИ                           ///
    ///////////////////////////////////////////////////////////////////////////

    INIDocument::INIDocument(IniOptions options)
        : _options(std::move(options))
    {
    }

    INIDocument::INIDocument(const std::string& filePath, IniOptions options)
        : _options(std::move(options))
    {
        LoadFromFile(filePath);
    }

    // Обновляет опции документа и при изменении caseSensitive перестраивает хеш-индексы.
    void INIDocument::SetOptions(IniOptions options)
    {
        const bool caseChanged = (_options.caseSensitive != options.caseSensitive);
        _options = std::move(options);

        if (caseChanged)
        {
            RebuildSectionIndex();
            for (Section& sec : _sections)
                RebuildEntryIndex(sec);
        }
    }

    // Очищает содержимое документа в памяти, сохраняя настройки и путь к файлу.
    void INIDocument::Clear() noexcept
    {
        _sections.clear();
        _sectionIndex.clear();
        _trailingComments.clear();
        _lastError.Clear();
        _detectedEncoding = IniEncoding::Utf8;
        _dirty = false;
    }


    ///////////////////////////////////////////////////////////////////////////
    ///                  ЗАГРУЗКА (FILE / STRING / STREAM)                  ///
    ///////////////////////////////////////////////////////////////////////////

    // Загружает INI-файл с диска в бинарном режиме (чтобы корректно определять BOM и UTF-16/UTF-32).
    bool INIDocument::LoadFromFile(const std::string& filePath)
    {
        _lastError.Clear();

        std::ifstream file(MakeFsPath(filePath), std::ios::in | std::ios::binary);
        if (!file.is_open())
        {
            _lastError = { IniErrorCode::FileOpenFailed, 0, "Failed to open INI file for reading: " + filePath };
            return false;
        }

        if (!LoadFromStream(file))
            return false;

        _filePath = filePath;
        return true;
    }

    // Читает весь поток в буфер и передаёт в LoadFromString().
    bool INIDocument::LoadFromStream(std::istream& stream)
    {
        _lastError.Clear();

        std::ostringstream ss;
        ss << stream.rdbuf();
        if (stream.bad())
        {
            _lastError = { IniErrorCode::FileReadFailed, 0, "I/O error while reading INI stream." };
            return false;
        }

        return LoadFromString(ss.str());
    }

    // Декодирует сырой буфер в UTF-8 с автоопределением кодировки и разбирает INI-структуру.
    bool INIDocument::LoadFromString(std::string_view content)
    {
        _lastError.Clear();

        // Определяем кодировку входного буфера и приводим текст к внутреннему UTF-8 без BOM.
        IniEncoding detected = IniEncoding::Utf8;
        std::string decodedUtf8 = other::utils::utf8::DecodeToUtf8(content, _options.fallbackEncoding, &detected);

        // Убираем хвостовой DOS-маркер конца файла 0x1A (Ctrl+Z) и возможные нулевые байты.
        while (!decodedUtf8.empty() && (decodedUtf8.back() == '\0' || static_cast<unsigned char>(decodedUtf8.back()) == 0x1AU))
            decodedUtf8.pop_back();

        if (decodedUtf8.find('\0') != std::string::npos)
            decodedUtf8.erase(std::remove(decodedUtf8.begin(), decodedUtf8.end(), '\0'), decodedUtf8.end());
        const std::string_view utf8View(decodedUtf8);

        // Разбираем во временные структуры (сильная гарантия: при ошибке старые данные не трогаются).
        std::vector<Section>                    parsedSections;
        std::unordered_map<std::string, size_t> parsedSectionIndex;
        std::vector<std::string>                pendingComments;

        auto findOrAddSection = [&](std::string_view name) -> size_t
        {
            const std::string norm = NormalizeKey(name);
            if (const auto it = parsedSectionIndex.find(norm); it != parsedSectionIndex.end())
                return it->second;

            const size_t idx = parsedSections.size();
            Section sec;
            sec.name = std::string(name);
            parsedSections.push_back(std::move(sec));
            parsedSectionIndex[norm] = idx;
            return idx;
        };

        std::optional<size_t> currentSectionIdx;
        size_t pos        = 0;
        size_t lineNumber = 0;
        std::string_view rawLine;

        while (NextLine(utf8View, pos, rawLine))
        {
            ++lineNumber;
            const std::string_view line = Trim(rawLine);

            // Пропускаем пустые строки.
            if (line.empty())
                continue;

            // Отдельная строка комментария (# или ;).
            if (line.front() == '#' || line.front() == ';')
            {
                pendingComments.emplace_back(line);
                continue;
            }

            // Заголовок секции [SectionName].
            if (line.front() == '[')
            {
                const size_t closeBracket = line.find(']');
                if (closeBracket == std::string_view::npos)
                {
                    _lastError = { IniErrorCode::InvalidSectionSyntax, lineNumber, "Missing closing ']' in section header." };
                    return false;
                }

                const std::string_view secName = Trim(line.substr(1, closeBracket - 1));
                if (secName.empty())
                {
                    _lastError = { IniErrorCode::InvalidSectionSyntax, lineNumber, "Empty section name." };
                    return false;
                }

                if (!IsValidIdentifier(secName, true))
                {
                    _lastError = { IniErrorCode::InvalidName, lineNumber, "Invalid section name: " + std::string(secName) };
                    return false;
                }

                // Проверяем остаток строки после ']': допустимы только пробелы и inline-комментарий.
                std::string inlineComment;
                const std::string_view tail = Trim(line.substr(closeBracket + 1));
                if (!tail.empty())
                {
                    if (_options.allowInlineComments && (tail.front() == '#' || tail.front() == ';'))
                    {
                        inlineComment = std::string(tail);
                    }
                    else
                    {
                        _lastError = { IniErrorCode::InvalidSectionSyntax, lineNumber, "Unexpected characters after ']' in section header." };
                        return false;
                    }
                }

                const std::string normSec = NormalizeKey(secName);
                const bool isNewSection   = (parsedSectionIndex.find(normSec) == parsedSectionIndex.end());
                const size_t idx          = findOrAddSection(secName);
                currentSectionIdx         = idx;

                if (isNewSection)
                {
                    parsedSections[idx].leadingComments = std::move(pendingComments);
                    pendingComments.clear();
                    parsedSections[idx].inlineComment = std::move(inlineComment);
                }
                else
                {
                    // Повторное объявление секции объединяется с существующей.
                    if (!inlineComment.empty())
                        parsedSections[idx].inlineComment = std::move(inlineComment);
                    if (!pendingComments.empty())
                    {
                        auto& dst = parsedSections[idx].leadingComments;
                        dst.insert(dst.end(),
                                   std::make_move_iterator(pendingComments.begin()),
                                   std::make_move_iterator(pendingComments.end()));
                        pendingComments.clear();
                    }
                }
                continue;
            }

            // Строка записи Key = Value (или ключ без '=', если allowValuelessKeys == true).
            const size_t eqPos = line.find('=');
            std::string_view keyName;
            std::string_view rhs;
            bool hasEquals = (eqPos != std::string_view::npos);

            if (!hasEquals)
            {
                if (!_options.allowValuelessKeys)
                {
                    _lastError = { IniErrorCode::MissingDelimiter, lineNumber, "Missing '=' delimiter in entry." };
                    return false;
                }

                keyName = line;
            }
            else
            {
                keyName = Trim(line.substr(0, eqPos));
                rhs     = line.substr(eqPos + 1);
                while (!rhs.empty() && IsSpaceOrTab(rhs.front()))
                    rhs.remove_prefix(1);
            }

            if (keyName.empty() || !IsValidIdentifier(keyName, false))
            {
                _lastError = { IniErrorCode::InvalidName, lineNumber, "Invalid entry key name." };
                return false;
            }

            if (!currentSectionIdx.has_value())
            {
                if (!_options.allowGlobalSection)
                {
                    _lastError = { IniErrorCode::EntryWithoutSection, lineNumber, "Entry found before any section header." };
                    return false;
                }

                currentSectionIdx = findOrAddSection("");
            }

            std::string decodedValue;
            std::string inlineComment;
            bool wasQuoted            = false;
            char quoteChar            = '"';
            bool parsedAsSingleQuoted = false;

            // Разбираем значение в кавычках (если правая часть начинается с '"' или '\'').
            if (hasEquals && !rhs.empty() && (rhs.front() == '"' || rhs.front() == '\''))
            {
                const char q = rhs.front();
                std::string candidate;
                bool closed = false;
                size_t i = 1;

                while (i < rhs.size())
                {
                    const char c = rhs[i];
                    if (_options.processEscapes && c == '\\' && (i + 1) < rhs.size())
                    {
                        const char next = rhs[i + 1];
                        switch (next)
                        {
                            case 'n':  candidate.push_back('\n'); break;
                            case 'r':  candidate.push_back('\r'); break;
                            case 't':  candidate.push_back('\t'); break;
                            case '\\': candidate.push_back('\\'); break;
                            case '"':  candidate.push_back('"');  break;
                            case '\'': candidate.push_back('\''); break;
                            case '#':  candidate.push_back('#');  break;
                            case ';':  candidate.push_back(';');  break;
                            default:
                                candidate.push_back('\\');
                                candidate.push_back(next);
                                break;
                        }

                        i += 2;
                        continue;
                    }

                    if (c == q)
                    {
                        closed = true;
                        ++i;
                        break;
                    }

                    candidate.push_back(c);
                    ++i;
                }

                if (!closed)
                {
                    if (_options.strictQuotes)
                    {
                        _lastError = { IniErrorCode::UnterminatedQuote, lineNumber, "Unterminated quoted string in entry value." };
                        return false;
                    }
                }
                else
                {
                    const std::string_view afterQuote = Trim(rhs.substr(i));
                    if (afterQuote.empty())
                    {
                        decodedValue         = std::move(candidate);
                        wasQuoted            = true;
                        quoteChar            = q;
                        parsedAsSingleQuoted = true;
                    }
                    else if (_options.allowInlineComments && (afterQuote.front() == '#' || afterQuote.front() == ';'))
                    {
                        decodedValue         = std::move(candidate);
                        inlineComment        = std::string(afterQuote);
                        wasQuoted            = true;
                        quoteChar            = q;
                        parsedAsSingleQuoted = true;
                    }
                    else if (_options.strictQuotes)
                    {
                        _lastError = { IniErrorCode::InvalidTrailingChars, lineNumber, "Unexpected characters after closing quote." };
                        return false;
                    }
                    // При strictQuotes == false оставляем parsedAsSingleQuoted == false:
                }
            }

            // Если строка не разобралась как единая строка в кавычках — читаем как обычное/составное значение.
            if (hasEquals && !parsedAsSingleQuoted)
            {
                size_t commentPos = std::string_view::npos;
                if (_options.allowInlineComments)
                {
                    char inQuote = '\0';
                    for (size_t i = 0; i < rhs.size(); ++i)
                    {
                        const char c = rhs[i];
                        if (_options.processEscapes && inQuote != '\0' && c == '\\' && (i + 1) < rhs.size())
                        {
                            ++i;
                            continue;
                        }

                        if (inQuote != '\0')
                        {
                            if (c == inQuote)
                                inQuote = '\0';
                        }
                        else if (c == '"' || c == '\'')
                        {
                            inQuote = c;
                        }
                        // Вне кавычек '#' и ';' считаются началом inline-комментария только в начале значения
                        // или после пробела/табуляции (чтобы не обрезать пути C:\a;C:\b и цвета #FF00AA).
                        else if ((c == '#' || c == ';') && (i == 0 || IsSpaceOrTab(rhs[i - 1])))
                        {
                            commentPos = i;
                            break;
                        }
                    }
                }

                if (commentPos != std::string_view::npos)
                {
                    decodedValue  = std::string(Trim(rhs.substr(0, commentPos)));
                    inlineComment = std::string(Trim(rhs.substr(commentPos)));
                }
                else
                {
                    decodedValue = std::string(Trim(rhs));
                }
            }

            if (hasEquals && decodedValue.empty() && !wasQuoted && !_options.allowEmptyValues)
            {
                _lastError = { IniErrorCode::InvalidName, lineNumber, "Empty entry value is not allowed." };
                return false;
            }

            Section& sec = parsedSections[*currentSectionIdx];
            const std::string normKey = NormalizeKey(keyName);

            if (const auto it = sec.entryIndex.find(normKey); it != sec.entryIndex.end())
            {
                // При дубликате ключа в одной секции побеждает последнее значение.
                Entry& existing    = sec.entries[it->second];
                existing.value     = std::move(decodedValue);
                existing.wasQuoted = wasQuoted;
                existing.quoteChar = quoteChar;

                if (!inlineComment.empty())
                    existing.inlineComment = std::move(inlineComment);

                if (!pendingComments.empty())
                {
                    existing.leadingComments.insert(existing.leadingComments.end(), std::make_move_iterator(pendingComments.begin()), std::make_move_iterator(pendingComments.end()));
                    pendingComments.clear();
                }
            }
            else
            {
                Entry entry;
                entry.key             = std::string(keyName);
                entry.value           = std::move(decodedValue);
                entry.wasQuoted       = wasQuoted;
                entry.quoteChar       = quoteChar;
                entry.leadingComments = std::move(pendingComments);
                entry.inlineComment   = std::move(inlineComment);
                pendingComments.clear();

                sec.entryIndex[normKey] = sec.entries.size();
                sec.entries.push_back(std::move(entry));
            }
        }

        // Коммитим разобранное дерево и определённую кодировку целиком.
        _sections         = std::move(parsedSections);
        _sectionIndex     = std::move(parsedSectionIndex);
        _trailingComments = std::move(pendingComments);
        _detectedEncoding = detected;
        _dirty            = false;
        return true;
    }


    ///////////////////////////////////////////////////////////////////////////
    ///                  СОХРАНЕНИЕ (FILE / STRING / STREAM)                ///
    ///////////////////////////////////////////////////////////////////////////

    // Сериализует документ в строку UTF-8 с сохранением порядка секций, ключей и комментариев.
    std::string INIDocument::SaveToString() const
    {
        std::string out;
        const std::string& nl     = _options.lineEnding.empty() ? "\n" : _options.lineEnding;
        const std::string_view eq = _options.spacesAroundEquals ? " = " : "=";

        bool wroteAnything = false;

        for (size_t s = 0; s < _sections.size(); ++s)
        {
            const Section& sec = _sections[s];

            if (wroteAnything && _options.blankLineBetweenSections)
                out.append(nl);

            // Блочные комментарии перед секцией.
            for (const std::string& comment : sec.leadingComments)
            {
                out.append(comment);
                out.append(nl);
                wroteAnything = true;
            }

            // Заголовок секции (пропускаем для глобальной безымянной секции "").
            if (!sec.name.empty())
            {
                out.push_back('[');
                out.append(sec.name);
                out.push_back(']');
                if (!sec.inlineComment.empty())
                {
                    out.push_back(' ');
                    out.append(sec.inlineComment);
                }
                out.append(nl);
                wroteAnything = true;
            }

            // Записи внутри секции.
            for (const Entry& entry : sec.entries)
            {
                for (const std::string& comment : entry.leadingComments)
                {
                    out.append(comment);
                    out.append(nl);
                    wroteAnything = true;
                }

                out.append(entry.key);
                out.append(eq);
                out.append(FormatValue(entry));

                if (!entry.inlineComment.empty())
                {
                    out.push_back(' ');
                    out.append(entry.inlineComment);
                }
                out.append(nl);
                wroteAnything = true;
            }
        }

        // Хвостовые комментарии в конце файла.
        if (!_trailingComments.empty())
        {
            if (wroteAnything && _options.blankLineBetweenSections)
                out.append(nl);

            for (const std::string& comment : _trailingComments)
            {
                out.append(comment);
                out.append(nl);
            }
        }

        return out;
    }

    // Записывает документ в выходной поток с учётом целевой кодировки _options.saveEncoding.
    bool INIDocument::SaveToStream(std::ostream& stream)
    {
        _lastError.Clear();
        const IniEncoding targetEncoding = (_options.saveEncoding == IniEncoding::Auto) ? _detectedEncoding : _options.saveEncoding;
        const std::string serialized     = other::utils::utf8::EncodeFromUtf8(SaveToString(), targetEncoding);

        stream.write(serialized.data(), static_cast<std::streamsize>(serialized.size()));
        if (!stream.good())
        {
            _lastError = { IniErrorCode::FileWriteFailed, 0, "I/O error while writing INI stream." };
            return false;
        }
        return true;
    }

    // Сохраняет документ в ранее связанный файл.
    bool INIDocument::Save()
    {
        if (_filePath.empty())
        {
            _lastError = { IniErrorCode::FileOpenFailed, 0, "No file path associated with INIDocument. Use SaveToFile()." };
            return false;
        }
        return SaveToFile(_filePath);
    }

    // Сохраняет документ на диск (атомарно через .tmp или напрямую) в выбранной кодировке.
    bool INIDocument::SaveToFile(const std::string& filePath)
    {
        _lastError.Clear();

        const IniEncoding targetEncoding     = (_options.saveEncoding == IniEncoding::Auto) ? _detectedEncoding : _options.saveEncoding;
        const std::string serialized         = other::utils::utf8::EncodeFromUtf8(SaveToString(), targetEncoding);
        const std::filesystem::path targetPath = MakeFsPath(filePath);

        if (_options.atomicSave)
        {
            // Записываем во временный файл рядом с целевым для защиты от повреждения при сбое.
            const std::filesystem::path tempPath = MakeFsPath(filePath + ".tmp");
            {
                std::ofstream tmpFile(tempPath, std::ios::out | std::ios::binary | std::ios::trunc);
                if (!tmpFile.is_open())
                {
                    _lastError = { IniErrorCode::FileOpenFailed, 0, "Failed to create temporary INI file: " + filePath + ".tmp" };
                    return false;
                }

                tmpFile.write(serialized.data(), static_cast<std::streamsize>(serialized.size()));
                tmpFile.flush();
                if (!tmpFile.good())
                {
                    tmpFile.close();
                    std::error_code removeEc;
                    std::filesystem::remove(tempPath, removeEc);
                    _lastError = { IniErrorCode::FileWriteFailed, 0, "Failed to write temporary INI file." };
                    return false;
                }
            }

            std::error_code ec;
            std::filesystem::rename(tempPath, targetPath, ec);
            if (ec)
            {
                // На Windows rename может отказать при перезаписи существующего файла — используем copy_file + remove.
                std::error_code copyEc;
                std::filesystem::copy_file(tempPath, targetPath, std::filesystem::copy_options::overwrite_existing, copyEc);
                std::error_code removeEc;
                std::filesystem::remove(tempPath, removeEc);

                if (copyEc)
                {
                    _lastError = { IniErrorCode::FileWriteFailed, 0, "Failed to replace target INI file: " + copyEc.message() };
                    return false;
                }
            }
        }
        else
        {
            std::ofstream file(targetPath, std::ios::out | std::ios::binary | std::ios::trunc);
            if (!file.is_open())
            {
                _lastError = { IniErrorCode::FileOpenFailed, 0, "Failed to open INI file for writing: " + filePath };
                return false;
            }

            file.write(serialized.data(), static_cast<std::streamsize>(serialized.size()));
            file.flush();
            if (!file.good())
            {
                _lastError = { IniErrorCode::FileWriteFailed, 0, "Failed to write INI file: " + filePath };
                return false;
            }
        }

        _filePath = filePath;
        _dirty    = false;
        return true;
    }


    ///////////////////////////////////////////////////////////////////////////
    ///                        ТИПИЗИРОВАННОЕ ЧТЕНИЕ                        ///
    ///////////////////////////////////////////////////////////////////////////

    bool INIDocument::TryGetString(std::string_view section, std::string_view key, std::string& outValue) const
    {
        const Entry* entry = FindEntry(section, key);
        if (!entry)
            return false;

        outValue = entry->value;
        return true;
    }

    std::string INIDocument::GetString(std::string_view section, std::string_view key, std::string_view defaultValue) const
    {
        const Entry* entry = FindEntry(section, key);
        return entry ? entry->value : std::string(defaultValue);
    }

    bool INIDocument::TryGetInt(std::string_view section, std::string_view key, int64_t& outValue) const
    {
        const Entry* entry = FindEntry(section, key);
        if (!entry)
            return false;

        const std::string_view sv = Trim(entry->value);
        if (sv.empty())
            return false;

        int64_t val = 0;
        const char* first = sv.data();
        const char* last  = sv.data() + sv.size();
        const auto [ptr, ec] = std::from_chars(first, last, val, 10);
        if (ec != std::errc{} || ptr != last)
            return false;

        outValue = val;
        return true;
    }

    int64_t INIDocument::GetInt(std::string_view section, std::string_view key, int64_t defaultValue) const
    {
        int64_t val = 0;
        return TryGetInt(section, key, val) ? val : defaultValue;
    }

    bool INIDocument::TryGetUInt(std::string_view section, std::string_view key, uint64_t& outValue) const
    {
        const Entry* entry = FindEntry(section, key);
        if (!entry)
            return false;

        const std::string_view sv = Trim(entry->value);
        if (sv.empty())
            return false;

        uint64_t val = 0;
        const char* first = sv.data();
        const char* last  = sv.data() + sv.size();
        const auto [ptr, ec] = std::from_chars(first, last, val, 10);
        if (ec != std::errc{} || ptr != last)
            return false;

        outValue = val;
        return true;
    }

    uint64_t INIDocument::GetUInt(std::string_view section, std::string_view key, uint64_t defaultValue) const
    {
        uint64_t val = 0;
        return TryGetUInt(section, key, val) ? val : defaultValue;
    }

    bool INIDocument::TryGetHex(std::string_view section, std::string_view key, uint64_t& outValue, bool requirePrefix) const
    {
        const Entry* entry = FindEntry(section, key);
        if (!entry)
            return false;

        std::string_view sv = Trim(entry->value);
        const bool hasPrefix = (sv.size() > 2 && sv[0] == '0' && (sv[1] == 'x' || sv[1] == 'X'));
        if (requirePrefix && !hasPrefix)
            return false;

        if (hasPrefix)
            sv.remove_prefix(2);

        return ParseHexExact(sv, outValue);
    }

    uint64_t INIDocument::GetHex(std::string_view section, std::string_view key, uint64_t defaultValue, bool requirePrefix) const
    {
        uint64_t val = 0;
        return TryGetHex(section, key, val, requirePrefix) ? val : defaultValue;
    }

    bool INIDocument::TryGetDouble(std::string_view section, std::string_view key, double& outValue) const
    {
        const Entry* entry = FindEntry(section, key);
        if (!entry)
            return false;

        const std::string_view sv = Trim(entry->value);
        if (sv.empty())
            return false;

        // std::from_chars всегда использует '.' независимо от системной локали.
        double val = 0.0;
        const char* first = sv.data();
        const char* last  = sv.data() + sv.size();
        const auto [ptr, ec] = std::from_chars(first, last, val);
        if (ec != std::errc{} || ptr != last || !std::isfinite(val))
            return false;

        outValue = val;
        return true;
    }

    double INIDocument::GetDouble(std::string_view section, std::string_view key, double defaultValue) const
    {
        double val = 0.0;
        return TryGetDouble(section, key, val) ? val : defaultValue;
    }

    bool INIDocument::TryGetBool(std::string_view section, std::string_view key, bool& outValue) const
    {
        const Entry* entry = FindEntry(section, key);
        if (!entry)
            return false;

        const std::string_view sv = Trim(entry->value);
        if (AsciiEqualsIgnoreCase(sv, "true") || AsciiEqualsIgnoreCase(sv, "yes") || AsciiEqualsIgnoreCase(sv, "on") || sv == "1")
        {
            outValue = true;
            return true;
        }

        if (AsciiEqualsIgnoreCase(sv, "false") || AsciiEqualsIgnoreCase(sv, "no") || AsciiEqualsIgnoreCase(sv, "off") || sv == "0")
        {
            outValue = false;
            return true;
        }

        return false;
    }

    bool INIDocument::GetBool(std::string_view section, std::string_view key, bool defaultValue) const
    {
        bool val = false;
        return TryGetBool(section, key, val) ? val : defaultValue;
    }


    ///////////////////////////////////////////////////////////////////////////
    ///                        ТИПИЗИРОВАННАЯ ЗАПИСЬ                        ///
    ///////////////////////////////////////////////////////////////////////////

    bool INIDocument::SetString(std::string_view section, std::string_view key, std::string_view value, std::optional<std::string_view> inlineComment)
    {
        _lastError.Clear();

        if (!IsValidIdentifier(section, true))
        {
            _lastError = { IniErrorCode::InvalidName, 0, "Invalid section name: " + std::string(section) };
            return false;
        }

        if (!IsValidIdentifier(key, false))
        {
            _lastError = { IniErrorCode::InvalidName, 0, "Invalid key name: " + std::string(key) };
            return false;
        }

        Section& sec = GetOrCreateSection(section);
        const std::string normKey = NormalizeKey(key);

        if (const auto it = sec.entryIndex.find(normKey); it != sec.entryIndex.end())
        {
            Entry& existing = sec.entries[it->second];
            existing.value  = std::string(value);
            if (inlineComment.has_value())
                existing.inlineComment = inlineComment->empty() ? std::string{} : FormatCommentLine(*inlineComment);
        }
        else
        {
            Entry entry;
            entry.key   = std::string(key);
            entry.value = std::string(value);
            if (inlineComment.has_value() && !inlineComment->empty())
                entry.inlineComment = FormatCommentLine(*inlineComment);

            sec.entryIndex[normKey] = sec.entries.size();
            sec.entries.push_back(std::move(entry));
        }

        _dirty = true;
        return true;
    }

    bool INIDocument::SetInt(std::string_view section, std::string_view key, int64_t value, std::optional<std::string_view> inlineComment)
    {
        char buf[32]{};
        const auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), value, 10);
        if (ec != std::errc{})
            return false;

        return SetString(section, key, std::string_view(buf, static_cast<size_t>(ptr - buf)), inlineComment);
    }

    bool INIDocument::SetUInt(std::string_view section, std::string_view key, uint64_t value, std::optional<std::string_view> inlineComment)
    {
        char buf[32]{};
        const auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), value, 10);
        if (ec != std::errc{})
            return false;

        return SetString(section, key, std::string_view(buf, static_cast<size_t>(ptr - buf)), inlineComment);
    }

    bool INIDocument::SetHex(std::string_view section, std::string_view key, uint64_t value, bool uppercase, size_t minDigits, std::optional<std::string_view> inlineComment)
    {
        char raw[24]{};
        const auto [ptr, ec] = std::to_chars(raw, raw + sizeof(raw), value, 16);
        if (ec != std::errc{})
            return false;

        std::string hexDigits(raw, static_cast<size_t>(ptr - raw));
        if (uppercase)
        {
            for (char& c : hexDigits)
            {
                if (c >= 'a' && c <= 'f')
                    c = static_cast<char>(c - 'a' + 'A');
            }
        }

        std::string formatted = "0x";
        if (hexDigits.size() < minDigits)
            formatted.append(minDigits - hexDigits.size(), '0');
        formatted.append(hexDigits);

        return SetString(section, key, formatted, inlineComment);
    }

    bool INIDocument::SetDouble(std::string_view section, std::string_view key, double value, std::optional<std::string_view> inlineComment)
    {
        if (!std::isfinite(value))
        {
            _lastError = { IniErrorCode::InvalidName, 0, "Cannot store non-finite floating-point value (NaN/Inf)." };
            return false;
        }

        // std::to_chars всегда использует точку '.' независимо от локали процесса.
        char buf[64]{};
        const auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), value);
        if (ec != std::errc{})
            return false;

        return SetString(section, key, std::string_view(buf, static_cast<size_t>(ptr - buf)), inlineComment);
    }

    bool INIDocument::SetBool(std::string_view section, std::string_view key, bool value, std::optional<std::string_view> inlineComment)
    {
        return SetString(section, key, value ? "true" : "false", inlineComment);
    }


    ///////////////////////////////////////////////////////////////////////////
    ///              УПРАВЛЕНИЕ СТРУКТУРОЙ И КОММЕНТАРИЯМИ                  ///
    ///////////////////////////////////////////////////////////////////////////

    bool INIDocument::HasSection(std::string_view section) const
    {
        return FindSection(section) != nullptr;
    }

    bool INIDocument::HasKey(std::string_view section, std::string_view key) const
    {
        return FindEntry(section, key) != nullptr;
    }

    bool INIDocument::RemoveKey(std::string_view section, std::string_view key)
    {
        Section* sec = FindSection(section);
        if (!sec)
            return false;

        const auto it = sec->entryIndex.find(NormalizeKey(key));
        if (it == sec->entryIndex.end())
            return false;

        const size_t idx = it->second;
        sec->entries.erase(sec->entries.begin() + static_cast<std::ptrdiff_t>(idx));
        RebuildEntryIndex(*sec);
        _dirty = true;
        return true;
    }

    bool INIDocument::RemoveSection(std::string_view section)
    {
        const auto it = _sectionIndex.find(NormalizeKey(section));
        if (it == _sectionIndex.end())
            return false;

        const size_t idx = it->second;
        _sections.erase(_sections.begin() + static_cast<std::ptrdiff_t>(idx));
        RebuildSectionIndex();
        _dirty = true;
        return true;
    }

    std::vector<std::string> INIDocument::GetSections() const
    {
        std::vector<std::string> result;
        result.reserve(_sections.size());
        for (const Section& sec : _sections)
            result.push_back(sec.name);
        return result;
    }

    std::vector<std::string> INIDocument::GetKeys(std::string_view section) const
    {
        std::vector<std::string> result;
        const Section* sec = FindSection(section);
        if (!sec)
            return result;

        result.reserve(sec->entries.size());
        for (const Entry& entry : sec->entries)
            result.push_back(entry.key);
        return result;
    }

    size_t INIDocument::KeyCount(std::string_view section) const
    {
        const Section* sec = FindSection(section);
        return sec ? sec->entries.size() : 0;
    }

    bool INIDocument::SetSectionComments(std::string_view section, const std::vector<std::string>& comments)
    {
        _lastError.Clear();
        if (!IsValidIdentifier(section, true))
        {
            _lastError = { IniErrorCode::InvalidName, 0, "Invalid section name: " + std::string(section) };
            return false;
        }

        Section& sec = GetOrCreateSection(section);
        sec.leadingComments.clear();
        sec.leadingComments.reserve(comments.size());
        for (const std::string& line : comments)
            sec.leadingComments.push_back(FormatCommentLine(line));

        _dirty = true;
        return true;
    }

    bool INIDocument::SetKeyComments(std::string_view section, std::string_view key, const std::vector<std::string>& comments)
    {
        Entry* entry = FindEntry(section, key);
        if (!entry)
            return false;

        entry->leadingComments.clear();
        entry->leadingComments.reserve(comments.size());
        for (const std::string& line : comments)
            entry->leadingComments.push_back(FormatCommentLine(line));

        _dirty = true;
        return true;
    }

    void INIDocument::SetTrailingComments(const std::vector<std::string>& comments)
    {
        _trailingComments.clear();
        _trailingComments.reserve(comments.size());
        for (const std::string& line : comments)
            _trailingComments.push_back(FormatCommentLine(line));

        _dirty = true;
    }

    // Формирует подробный текстовый дамп состояния, настроек, секций, ключей и комментариев в виде строки.
    std::string INIDocument::Dump() const
    {
        std::ostringstream stream;
        // Подсчитываем суммарное количество ключей по всем секциям документа.
        size_t totalKeys = 0;
        for (const Section& sec : _sections)
            totalKeys += sec.entries.size();

        auto boolStr = [](bool v) noexcept -> const char*
        {
            return v ? "true" : "false";
        };

        auto formatLineEnding = [](const std::string& le) -> std::string
        {
            if (le == "\r\n")
                return "CRLF";
            if (le == "\n")
                return "LF";
            if (le == "\r")
                return "CR";
            return le;
        };

        // Общее состояние и метаданные документа.
        stream << "=== INIDocument Dump ===\n";
        stream << "FilePath         : " << (_filePath.empty() ? "<none>" : _filePath) << '\n';
        stream << "DetectedEncoding : " << EncodingToString(_detectedEncoding) << '\n';
        stream << "IsDirty          : " << boolStr(_dirty) << '\n';
        stream << "Empty            : " << boolStr(Empty()) << '\n';
        stream << "Sections         : " << _sections.size() << '\n';
        stream << "TotalKeys        : " << totalKeys << '\n';
        stream << "LastError        : " << ErrorCodeToString(_lastError.code);

        if (static_cast<bool>(_lastError))
            stream << " (line=" << _lastError.line << ", msg=\"" << _lastError.message << "\")";
        stream << '\n';

        // Все активные параметры парсинга и сериализации (IniOptions).
        stream << "\n[Options]\n";
        stream << "  caseSensitive            = " << boolStr(_options.caseSensitive) << '\n';
        stream << "  strictNames              = " << boolStr(_options.strictNames) << '\n';
        stream << "  strictQuotes             = " << boolStr(_options.strictQuotes) << '\n';
        stream << "  processEscapes           = " << boolStr(_options.processEscapes) << '\n';
        stream << "  allowGlobalSection       = " << boolStr(_options.allowGlobalSection) << '\n';
        stream << "  allowInlineComments      = " << boolStr(_options.allowInlineComments) << '\n';
        stream << "  allowEmptyValues         = " << boolStr(_options.allowEmptyValues) << '\n';
        stream << "  allowValuelessKeys       = " << boolStr(_options.allowValuelessKeys) << '\n';
        stream << "  spacesAroundEquals       = " << boolStr(_options.spacesAroundEquals) << '\n';
        stream << "  blankLineBetweenSections = " << boolStr(_options.blankLineBetweenSections) << '\n';
        stream << "  atomicSave               = " << boolStr(_options.atomicSave) << '\n';
        stream << "  defaultCommentChar       = '" << _options.defaultCommentChar << "'\n";
        stream << "  lineEnding               = " << formatLineEnding(_options.lineEnding) << '\n';
        stream << "  fallbackEncoding         = " << EncodingToString(_options.fallbackEncoding) << '\n';
        stream << "  saveEncoding             = " << EncodingToString(_options.saveEncoding) << '\n';

        // Содержимое всех секций, ключей и комментариев.
        stream << "\n[Data]\n";
        if (_sections.empty())
        {
            stream << "  <empty>\n";
        }
        else
        {
            for (size_t s = 0; s < _sections.size(); ++s)
            {
                const Section& sec = _sections[s];
                const std::string secTitle = sec.name.empty() ? "<global>" : ("[" + sec.name + "]");
                stream << "  Section #" << s << ": " << secTitle
                       << " (keys=" << sec.entries.size() << ")";

                if (!sec.inlineComment.empty())
                    stream << "  inlineComment=\"" << sec.inlineComment << "\"";
                stream << '\n';

                for (const std::string& c : sec.leadingComments)
                    stream << "    #section-comment: " << c << '\n';

                for (size_t k = 0; k < sec.entries.size(); ++k)
                {
                    const Entry& entry = sec.entries[k];
                    for (const std::string& c : entry.leadingComments)
                        stream << "      #key-comment: " << c << '\n';

                    stream << "    [" << k << "] " << entry.key
                           << " = \"" << entry.value << "\""
                           << " (wasQuoted=" << boolStr(entry.wasQuoted);
                    if (entry.wasQuoted)
                        stream << ", quoteChar='" << entry.quoteChar << "'";
                    stream << ")";
                    if (!entry.inlineComment.empty())
                        stream << " inlineComment=\"" << entry.inlineComment << "\"";
                    stream << '\n';
                }
            }
        }

        // Хвостовые комментарии в конце файла (если присутствуют).
        if (!_trailingComments.empty())
        {
            stream << "\n[TrailingComments]\n";
            for (const std::string& c : _trailingComments)
                stream << "  " << c << '\n';
        }

        return stream.str();
    }
}
