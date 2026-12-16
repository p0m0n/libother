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
#include "Utils.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    using namespace other::config;

    /**
     * @brief Преобразует код ошибки `IniErrorCode` в читаемое имя для консольного лога.
     * @param [in] code Код ошибки `IniErrorCode`.
     * @return Строковое имя значения перечисления.
     */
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

    /**
     * @class TestRunner
     * @brief Вспомогательный регистратор проверок с подробным консольным логированием успехов и ошибок.
     */
    class TestRunner
    {
    private:
        size_t      _totalPassed    = 0; ///< Суммарное количество пройденных проверок.
        size_t      _totalFailed    = 0; ///< Суммарное количество проваленных проверок.
        size_t      _suitesPassed   = 0; ///< Количество полностью пройденных сценариев.
        size_t      _suitesFailed   = 0; ///< Количество сценариев с ошибками.
        size_t      _curSuiteFailed = 0; ///< Количество ошибок в текущем сценарии.
        std::string _curSuiteName;       ///< Название текущего сценария.

    public:
        void BeginSuite(const std::string& name)
        {
            _curSuiteName   = name;
            _curSuiteFailed = 0;
            std::cout << "\n========================================================================\n"
                      << "[TEST] " << name << '\n'
                      << "========================================================================\n";
        }

        void EndSuite()
        {
            if (_curSuiteFailed == 0)
            {
                ++_suitesPassed;
                std::cout << "[SUITE OK]     " << _curSuiteName << '\n';
            }
            else
            {
                ++_suitesFailed;
                std::cerr << "[SUITE FAILED] " << _curSuiteName
                          << " (ошибок: " << _curSuiteFailed << ")\n";
            }
        }

        void Info(const std::string& message) const
        {
            std::cout << "  [INFO] " << message << '\n';
        }

        bool Check(bool condition, const std::string& message, const IniError* err = nullptr)
        {
            if (condition)
            {
                ++_totalPassed;
                std::cout << "  [PASS] " << message << '\n';
                return true;
            }

            ++_totalFailed;
            ++_curSuiteFailed;
            std::cerr << "  [FAIL] " << message;
            if (err != nullptr && *err)
            {
                std::cerr << " | IniError{code=" << ErrorCodeToString(err->code)
                          << ", line=" << err->line
                          << ", msg=\"" << err->message << "\"}";
            }
            std::cerr << '\n';
            return false;
        }

        int PrintSummary() const
        {
            std::cout << "\n########################################################################\n"
                      << "  ИТОГОВЫЙ ОТЧЁТ ТЕСТИРОВАНИЯ INIDocument\n"
                      << "  Сценариев OK:    " << _suitesPassed << '\n'
                      << "  Сценариев FAIL:  " << _suitesFailed << '\n'
                      << "  Проверок PASS:   " << _totalPassed << '\n'
                      << "  Проверок FAIL:   " << _totalFailed << '\n'
                      << "########################################################################\n";

            return (_totalFailed == 0 && _suitesFailed == 0) ? 0 : 1;
        }
    };

    /**
     * @class TempDirGuard
     * @brief RAII-обёртка над временным каталогом теста — автоматически удаляет все созданные файлы при выходе.
     */
    class TempDirGuard
    {
    private:
        std::filesystem::path _dir; ///< Путь к временной директории.

    public:
        TempDirGuard()
        {
            const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
            _dir = std::filesystem::temp_directory_path() / ("libother_ini_test_" + std::to_string(stamp));
            std::error_code ec;
            std::filesystem::create_directories(_dir, ec);
        }

        ~TempDirGuard()
        {
            std::error_code ec;
            std::filesystem::remove_all(_dir, ec);
        }

        TempDirGuard(const TempDirGuard&) = delete;
        TempDirGuard& operator=(const TempDirGuard&) = delete;

        std::string FileUtf8(const std::string& utf8Filename) const
        {
            std::u8string u8Name(utf8Filename.size(), u8'\0');
            for (size_t i = 0; i < utf8Filename.size(); ++i)
                u8Name[i] = static_cast<char8_t>(static_cast<unsigned char>(utf8Filename[i]));

            const std::filesystem::path full = _dir / std::filesystem::path(u8Name);
            const std::u8string u8Full = full.u8string();
            return std::string(reinterpret_cast<const char*>(u8Full.data()), u8Full.size());
        }

        std::filesystem::path FilePath(const std::string& utf8Filename) const
        {
            std::u8string u8Name(utf8Filename.size(), u8'\0');
            for (size_t i = 0; i < utf8Filename.size(); ++i)
                u8Name[i] = static_cast<char8_t>(static_cast<unsigned char>(utf8Filename[i]));
            return _dir / std::filesystem::path(u8Name);
        }
    };

    // Вспомогательная функция: кодирует ASCII-текст в UTF-16 LE или BE (с BOM или без).
    std::string MakeUtf16Ascii(std::string_view ascii, bool bigEndian, bool withBom)
    {
        std::string out;
        if (withBom)
            out.append(bigEndian ? "\xFE\xFF" : "\xFF\xFE", 2);
        for (char c : ascii)
        {
            if (bigEndian)
            {
                out.push_back('\0');
                out.push_back(c);
            }
            else
            {
                out.push_back(c);
                out.push_back('\0');
            }
        }
        return out;
    }

    // Вспомогательная функция: кодирует ASCII-текст в UTF-32 LE или BE с BOM.
    std::string MakeUtf32Ascii(std::string_view ascii, bool bigEndian)
    {
        std::string out;
        out.append(bigEndian ? "\x00\x00\xFE\xFF" : "\xFF\xFE\x00\x00", 4);
        for (char c : ascii)
        {
            if (bigEndian)
            {
                out.push_back('\0');
                out.push_back('\0');
                out.push_back('\0');
                out.push_back(c);
            }
            else
            {
                out.push_back(c);
                out.push_back('\0');
                out.push_back('\0');
                out.push_back('\0');
            }
        }
        return out;
    }

    // =========================================================================
    // ТЕСТ 1: БАЗОВОЕ СОСТОЯНИЕ, CLEAR, ISDIRTY, COPY И MOVE
    // =========================================================================

    void TestBasicStateCopyMove(TestRunner& tr)
    {
        tr.BeginSuite("1. Базовое состояние, IsDirty, Clear, копирование и перемещение");

        INIDocument doc;
        tr.Check(doc.Empty(), "Новый INIDocument пуст (Empty() == true)");
        tr.Check(!doc.HasError() && doc.LastError().code == IniErrorCode::None, "Ошибок нет (HasError() == false)");
        tr.Check(!doc.IsDirty(), "Новый INIDocument не имеет несохранённых изменений (IsDirty() == false)");
        tr.Check(doc.FilePath().empty(), "FilePath() пуст");
        tr.Check(doc.SectionCount() == 0, "SectionCount() == 0");

        tr.Check(doc.SetString("App", "Name", "DemoServer"), "SetString() добавил ключ App.Name", &doc.LastError());
        tr.Check(!doc.Empty() && doc.IsDirty() && doc.SectionCount() == 1,
                 "После SetString(): Empty()==false, IsDirty()==true, SectionCount()==1");

        INIDocument copyDoc(doc);
        tr.Check(copyDoc.GetString("App", "Name") == "DemoServer" && copyDoc.IsDirty(),
                 "Копия сохранила данные и состояние IsDirty");
        copyDoc.SetString("App", "Name", "ModifiedCopy");
        tr.Check(doc.GetString("App", "Name") == "DemoServer",
                 "Изменение копии не затрагивает оригинал");

        INIDocument movedDoc(std::move(copyDoc));
        tr.Check(movedDoc.GetString("App", "Name") == "ModifiedCopy",
                 "Перемещённый объект сохранил данные 'ModifiedCopy'");

        doc.Clear();
        tr.Check(doc.Empty() && !doc.IsDirty() && doc.SectionCount() == 0 && !doc.HasSection("App"),
                 "Clear() полностью очистил содержимое и сбросил IsDirty");

        tr.EndSuite();
    }

    // =========================================================================
    // ТЕСТ 2: BOM, ПЕРЕВОДЫ СТРОК, ГЛОБАЛЬНАЯ СЕКЦИЯ И ДУБЛИКАТЫ
    // =========================================================================

    void TestParsingStructureBomAndDuplicates(TestRunner& tr)
    {
        tr.BeginSuite("2. UTF-8 BOM, переводы строк (CRLF/LF/CR), глобальная секция и дубликаты");

        const std::string raw =
            "\xEF\xBB\xBF"
            "GlobalKey = GlobalVal\r\n"
            "EmptyKey =\r"
            "\n"
            "[Net]\r\n"
            "  Host = 127.0.0.1  \n"
            "Port = 8000\r"
            "Port = 9090\r\n"
            "[Other]\n"
            "Flag = 1\n"
            "[Net]\n"
            "Timeout = 30\n";

        INIDocument doc;
        tr.Check(doc.LoadFromString(raw), "LoadFromString() успешно разобрал текст с BOM и смешанными CRLF/LF/CR", &doc.LastError());
        tr.Check(doc.DetectedEncoding() == IniEncoding::Utf8Bom, "Определена кодировка IniEncoding::Utf8Bom");
        tr.Check(!doc.IsDirty(), "Сразу после LoadFromString() IsDirty() == false");

        tr.Check(doc.GetString("", "GlobalKey") == "GlobalVal", "Глобальный ключ GlobalKey == 'GlobalVal'");
        std::string emptyOut = "NOT_EMPTY";
        tr.Check(doc.TryGetString("", "EmptyKey", emptyOut) && emptyOut.empty(),
                 "Ключ с пустым значением (EmptyKey =) успешно прочитан как \"\"");

        tr.Check(doc.GetString("Net", "Host") == "127.0.0.1", "Пробелы вокруг значения обрезаны: Host == '127.0.0.1'");
        tr.Check(doc.GetInt("Net", "Port") == 9090, "При дубликате ключа Port победило последнее значение (9090)");
        tr.Check(doc.GetInt("Net", "Timeout") == 30, "Повторное объявление [Net] объединилось с существующей секцией");
        tr.Check(doc.SectionCount() == 3, "Всего 3 секции: \"\", \"Net\", \"Other\"");

        const auto sections = doc.GetSections();
        tr.Check(sections.size() == 3 && sections[0].empty() && sections[1] == "Net" && sections[2] == "Other",
                 "Порядок секций сохранён: \"\" -> \"Net\" -> \"Other\"");

        tr.EndSuite();
    }

    // =========================================================================
    // ТЕСТ 3: ВСЕ ТИПЫ ДАННЫХ (INT, UINT, HEX, DOUBLE, BOOL)
    // =========================================================================

    void TestAllDataTypes(TestRunner& tr)
    {
        tr.BeginSuite("3. Типизированное чтение/запись (Int, UInt, Hex, Double, Bool)");

        INIDocument doc;

        const int64_t minI64 = std::numeric_limits<int64_t>::min();
        const int64_t maxI64 = std::numeric_limits<int64_t>::max();
        doc.SetInt("Numbers", "MinInt", minI64);
        doc.SetInt("Numbers", "MaxInt", maxI64);
        doc.SetInt("Numbers", "Neg", -42);

        int64_t outI64 = 0;
        tr.Check(doc.TryGetInt("Numbers", "MinInt", outI64) && outI64 == minI64, "INT64_MIN записан и прочитан без потерь");
        tr.Check(doc.TryGetInt("Numbers", "MaxInt", outI64) && outI64 == maxI64, "INT64_MAX записан и прочитан без потерь");
        tr.Check(doc.GetInt("Numbers", "Neg") == -42, "Отрицательное число -42 прочитано верно");

        const uint64_t maxU64 = std::numeric_limits<uint64_t>::max();
        doc.SetUInt("Numbers", "MaxUInt", maxU64);
        uint64_t outU64 = 0;
        tr.Check(doc.TryGetUInt("Numbers", "MaxUInt", outU64) && outU64 == maxU64, "UINT64_MAX записан и прочитан без потерь");
        tr.Check(!doc.TryGetUInt("Numbers", "Neg", outU64), "TryGetUInt() отклоняет отрицательное значение '-42'");

        doc.SetHex("Numbers", "HexUpper", 0xCAFEBABEULL, true, 8);
        doc.SetHex("Numbers", "HexPad", 0xABULL, false, 4);
        doc.SetString("Numbers", "HexRaw", "deadbeef");

        tr.Check(doc.GetString("Numbers", "HexUpper") == "0xCAFEBABE", "SetHex(uppercase=true) -> '0xCAFEBABE'");
        tr.Check(doc.GetString("Numbers", "HexPad") == "0x00ab", "SetHex(uppercase=false, minDigits=4) -> '0x00ab'");
        tr.Check(doc.TryGetHex("Numbers", "HexUpper", outU64) && outU64 == 0xCAFEBABEULL, "TryGetHex() разобрал 0xCAFEBABE");
        tr.Check(!doc.TryGetHex("Numbers", "HexRaw", outU64, true), "TryGetHex(requirePrefix=true) отклонил строку без '0x'");
        tr.Check(doc.TryGetHex("Numbers", "HexRaw", outU64, false) && outU64 == 0xDEADBEEFULL, "TryGetHex(requirePrefix=false) разобрал 'deadbeef'");

        doc.SetDouble("Numbers", "Pi", 3.141592653589793);
        doc.SetString("Numbers", "Sci", "-1.25e-3");
        double outD = 0.0;
        tr.Check(doc.TryGetDouble("Numbers", "Pi", outD) && std::fabs(outD - 3.141592653589793) < 1e-12,
                 "Double Pi записан и прочитан точно");
        tr.Check(doc.TryGetDouble("Numbers", "Sci", outD) && std::fabs(outD - (-0.00125)) < 1e-12,
                 "Double в научной нотации '-1.25e-3' прочитан верно");
        tr.Check(!doc.SetDouble("Numbers", "BadNan", std::numeric_limits<double>::quiet_NaN()), "SetDouble(NaN) отклоняется");
        tr.Check(!doc.SetDouble("Numbers", "BadInf", std::numeric_limits<double>::infinity()), "SetDouble(+Inf) отклоняется");

        doc.SetBool("Flags", "BTrue", true);
        doc.SetBool("Flags", "BFalse", false);
        doc.SetString("Flags", "Yes", "YES");
        doc.SetString("Flags", "No", "No");
        doc.SetString("Flags", "On", "on");
        doc.SetString("Flags", "Off", "OFF");
        doc.SetString("Flags", "One", "1");
        doc.SetString("Flags", "Zero", "0");
        doc.SetString("Flags", "Garbage", "maybe");

        bool outB = false;
        tr.Check(doc.TryGetBool("Flags", "BTrue", outB) && outB, "Bool 'true' -> true");
        tr.Check(doc.TryGetBool("Flags", "BFalse", outB) && !outB, "Bool 'false' -> false");
        tr.Check(doc.GetBool("Flags", "Yes") && !doc.GetBool("Flags", "No", true), "Bool 'YES'/'No' распознаны");
        tr.Check(doc.GetBool("Flags", "On") && !doc.GetBool("Flags", "Off", true), "Bool 'on'/'OFF' распознаны");
        tr.Check(doc.GetBool("Flags", "One") && !doc.GetBool("Flags", "Zero", true), "Bool '1'/'0' распознаны");
        tr.Check(!doc.TryGetBool("Flags", "Garbage", outB) && doc.GetBool("Flags", "Garbage", true),
                 "Невалидный Bool 'maybe' возвращает false в TryGetBool и defaultValue в GetBool");

        tr.Check(doc.GetString("Missing", "K", "DEF") == "DEF"
                 && doc.GetInt("Missing", "K", -7) == -7
                 && doc.GetHex("Missing", "K", 0x55) == 0x55
                 && doc.GetDouble("Missing", "K", 2.5) == 2.5,
                 "Get*() для отсутствующей секции/ключа возвращает defaultValue");

        tr.EndSuite();
    }

    // =========================================================================
    // ТЕСТ 4: КАВЫЧКИ, ESCAPE-ПОСЛЕДОВАТЕЛЬНОСТИ И ROUND-TRIP
    // =========================================================================

    void TestQuotesEscapingAndRoundTrip(TestRunner& tr)
    {
        tr.BeginSuite("4. Кавычки, escape-последовательности и round-trip спецсимволов");

        IniOptions escOpts;
        escOpts.processEscapes = true;

        INIDocument doc(escOpts);
        doc.SetString("Text", "WithSpaces", "  leading and trailing  ");
        doc.SetString("Text", "WithHash", "color #FF00AA ; not a comment");
        doc.SetString("Text", "Multiline", "Line1\nLine2\tTabbed\\Slash\"Quote\"");
        doc.SetString("Text", "Utf8", "Привет, мир! Конфигурация сервера");

        const std::string dumped = doc.SaveToString();

        INIDocument reloaded(escOpts);
        tr.Check(reloaded.LoadFromString(dumped), "Повторная загрузка сериализованного INI прошла успешно", &reloaded.LastError());
        tr.Check(reloaded.GetString("Text", "WithSpaces") == "  leading and trailing  ",
                 "Ведущие и замыкающие пробелы сохранились через автоматические кавычки");
        tr.Check(reloaded.GetString("Text", "WithHash") == "color #FF00AA ; not a comment",
                 "Символы '#' и ';' внутри значения не обрезались как комментарий");
        tr.Check(reloaded.GetString("Text", "Multiline") == "Line1\nLine2\tTabbed\\Slash\"Quote\"",
                 "Escape-последовательности (\\n, \\t, \\\\, \\\") восстановились один в один");
        tr.Check(reloaded.GetString("Text", "Utf8") == "Привет, мир! Конфигурация сервера",
                 "UTF-8 кириллица сохранилась без искажений");

        INIDocument singleQ(escOpts);
        tr.Check(singleQ.LoadFromString("[S]\nKey = 'hello \\'world\\' #1' ; inline note\n"),
                 "Разобрана строка в одинарных кавычках с экранированной кавычкой и inline-комментарием", &singleQ.LastError());
        tr.Check(singleQ.GetString("S", "Key") == "hello 'world' #1",
                 "Декодированное значение в одинарных кавычках совпало");

        tr.EndSuite();
    }

    // =========================================================================
    // ТЕСТ 5: СОХРАНЕНИЕ КОММЕНТАРИЕВ (БЛОЧНЫХ, INLINE И ХВОСТОВЫХ)
    // =========================================================================

    void TestCommentsPreservation(TestRunner& tr)
    {
        tr.BeginSuite("5. Сохранение комментариев (блочных, строчных inline и хвостовых)");

        const std::string input =
            "# Header comment\n"
            "[Server] ; section inline\n"
            "; Port description\n"
            "Port = 8080 # tcp port\n"
            "Host = 0.0.0.0\n"
            "\n"
            "; Footer comment\n";

        INIDocument doc;
        tr.Check(doc.LoadFromString(input), "Исходный INI с комментариями загружен", &doc.LastError());

        doc.SetInt("Server", "Port", 9090);
        doc.SetString("Server", "Host", "127.0.0.1", "loopback only");
        doc.SetSectionComments("Logging", { "Настройки логирования" });
        doc.SetString("Logging", "Level", "Info");
        doc.SetKeyComments("Logging", "Level", { "Допустимые: Debug, Info, Error" });

        const std::string output = doc.SaveToString();

        tr.Check(output.find("# Header comment") != std::string::npos, "Блочный комментарий перед [Server] сохранён");
        tr.Check(output.find("[Server] ; section inline") != std::string::npos, "Inline-комментарий на секции сохранён");
        tr.Check(output.find("; Port description") != std::string::npos, "Блочный комментарий перед ключом Port сохранён");
        tr.Check(output.find("Port = 9090 # tcp port") != std::string::npos,
                 "При изменении Port сохранился прежний inline-комментарий '# tcp port'");
        tr.Check(output.find("Host = 127.0.0.1 ; loopback only") != std::string::npos,
                 "Новый inline-комментарий для Host оформлен с префиксом '; '");
        tr.Check(output.find("; Настройки логирования") != std::string::npos, "Блочный комментарий новой секции записан");
        tr.Check(output.find("; Footer comment") != std::string::npos, "Хвостовой комментарий в конце файла сохранён");

        doc.SetInt("Server", "Port", 9091, std::string_view(""));
        const std::string output2 = doc.SaveToString();
        tr.Check(output2.find("# tcp port") == std::string::npos && output2.find("Port = 9091\n") != std::string::npos,
                 "Передача пустого inlineComment удалила строчный комментарий у Port");

        tr.EndSuite();
    }

    // =========================================================================
    // ТЕСТ 6: ОПЦИИ IniOptions (РЕГИСТР, STRICT NAMES, ФОРМАТИРОВАНИЕ)
    // =========================================================================

    void TestIniOptionsModes(TestRunner& tr)
    {
        tr.BeginSuite("6. Режимы IniOptions (caseSensitive, strictNames, форматирование)");

        IniOptions ciOpts;
        ciOpts.caseSensitive = false;
        INIDocument ciDoc(ciOpts);
        tr.Check(ciDoc.LoadFromString("[Database]\nMaxConnections = 100\n"), "Загрузка в case-insensitive режиме", &ciDoc.LastError());
        tr.Check(ciDoc.HasSection("database") && ciDoc.HasSection("DATABASE"), "HasSection() нечувствителен к регистру");
        tr.Check(ciDoc.GetInt("DATABASE", "maxconnections") == 100, "GetInt() находит ключ независимо от регистра");

        ciDoc.SetInt("database", "MAXCONNECTIONS", 250);
        tr.Check(ciDoc.KeyCount("Database") == 1 && ciDoc.GetInt("Database", "MaxConnections") == 250,
                 "SetInt() с другим регистром обновил существующий ключ без дублирования");

        ciOpts.caseSensitive = true;
        ciDoc.SetOptions(ciOpts);
        tr.Check(ciDoc.HasKey("Database", "MaxConnections") && !ciDoc.HasKey("database", "maxconnections"),
                 "SetOptions(caseSensitive=true) перестроил индексы и включил учёт регистра");

        IniOptions strictOpts;
        strictOpts.strictNames        = true;
        strictOpts.allowGlobalSection = false;
        strictOpts.allowEmptyValues   = false;
        INIDocument strictDoc(strictOpts);

        tr.Check(strictDoc.LoadFromString("[Section_1]\nEntry_A = Value_1\n"),
                 "strictNames: валидные имена [A-Za-z0-9_]+ приняты", &strictDoc.LastError());
        tr.Check(!strictDoc.LoadFromString("[Bad-Section]\nEntry = 1\n")
                 && strictDoc.LastError().code == IniErrorCode::InvalidName,
                 "strictNames: дефис в имени секции отклонён с InvalidName");
        tr.Check(!strictDoc.LoadFromString("Orphan = 1\n")
                 && strictDoc.LastError().code == IniErrorCode::EntryWithoutSection,
                 "allowGlobalSection=false: ключ до секции отклонён с EntryWithoutSection");
        tr.Check(!strictDoc.LoadFromString("[S]\nEmpty =\n")
                 && strictDoc.LastError().code == IniErrorCode::InvalidName,
                 "allowEmptyValues=false: пустое значение отклонено");

        IniOptions fmtOpts;
        fmtOpts.allowInlineComments      = false;
        fmtOpts.spacesAroundEquals       = false;
        fmtOpts.blankLineBetweenSections = false;
        fmtOpts.lineEnding               = "\r\n";
        INIDocument fmtDoc(fmtOpts);

        tr.Check(fmtDoc.LoadFromString("[A]\nColor=#FF00FF\n[B]\nK=V\n"),
                 "allowInlineComments=false: '#' воспринят как часть значения", &fmtDoc.LastError());
        tr.Check(fmtDoc.GetString("A", "Color") == "#FF00FF", "Значение '#FF00FF' сохранилось без кавычек");
        const std::string crlfDump = fmtDoc.SaveToString();
        tr.Check(crlfDump == "[A]\r\nColor=#FF00FF\r\n[B]\r\nK=V\r\n",
                 "Форматирование без пробелов вокруг '=', без пустых строк и с CRLF совпало точно");

        tr.EndSuite();
    }

    // =========================================================================
    // ТЕСТ 7: УПРАВЛЕНИЕ СТРУКТУРОЙ (REMOVEKEY, REMOVESECTION, ИНДЕКСЫ)
    // =========================================================================

    void TestStructureMutationAndRemoval(TestRunner& tr)
    {
        tr.BeginSuite("7. Управление структурой: RemoveKey, RemoveSection, порядок и индексы");

        INIDocument doc;
        doc.SetInt("S1", "A", 1);
        doc.SetInt("S1", "B", 2);
        doc.SetInt("S1", "C", 3);
        doc.SetInt("S2", "X", 10);
        doc.SetInt("S3", "Y", 20);

        tr.Check(doc.RemoveKey("S1", "B"), "RemoveKey('S1', 'B') из середины секции успешен");
        tr.Check(!doc.RemoveKey("S1", "B"), "Повторный RemoveKey('S1', 'B') вернул false");
        tr.Check(!doc.HasKey("S1", "B") && doc.KeyCount("S1") == 2, "После удаления B: KeyCount('S1') == 2");
        tr.Check(doc.GetInt("S1", "A") == 1 && doc.GetInt("S1", "C") == 3,
                 "После перестроения индекса ключи A и C читаются корректно");

        const auto keysS1 = doc.GetKeys("S1");
        tr.Check(keysS1.size() == 2 && keysS1[0] == "A" && keysS1[1] == "C",
                 "Порядок оставшихся ключей в S1 сохранён: A -> C");

        tr.Check(doc.RemoveSection("S2"), "RemoveSection('S2') из середины документа успешен");
        tr.Check(!doc.RemoveSection("S2"), "Повторный RemoveSection('S2') вернул false");
        tr.Check(!doc.HasSection("S2") && doc.SectionCount() == 2, "После удаления S2: SectionCount() == 2");
        tr.Check(doc.GetInt("S3", "Y") == 20, "После перестроения индекса секция S3 по-прежнему доступна за O(1)");

        const auto secs = doc.GetSections();
        tr.Check(secs.size() == 2 && secs[0] == "S1" && secs[1] == "S3",
                 "Порядок секций сохранён: S1 -> S3");

        tr.EndSuite();
    }

    // =========================================================================
    // ТЕСТ 8: НЕГАТИВНЫЕ СЦЕНАРИИ, КОДЫ ОШИБОК И СИЛЬНАЯ ГАРАНТИЯ СОСТОЯНИЯ
    // =========================================================================

    void TestErrorsAndStrongGuarantee(TestRunner& tr)
    {
        tr.BeginSuite("8. Негативные сценарии, коды IniError, номера строк и сильная гарантия состояния");

        IniOptions strictQ;
        strictQ.strictQuotes = true;

        INIDocument doc(strictQ);
        doc.SetString("KeepMe", "Status", "Intact");

        tr.Check(!doc.LoadFromString("\n[BrokenSection\nKey = 1\n")
                 && doc.LastError().code == IniErrorCode::InvalidSectionSyntax
                 && doc.LastError().line == 2,
                 "Отсутствие ']' -> InvalidSectionSyntax, line=2");

        tr.Check(!doc.LoadFromString("[]\n")
                 && doc.LastError().code == IniErrorCode::InvalidSectionSyntax
                 && doc.LastError().line == 1,
                 "Пустая секция '[]' -> InvalidSectionSyntax, line=1");

        tr.Check(!doc.LoadFromString("[Valid] garbage\n")
                 && doc.LastError().code == IniErrorCode::InvalidSectionSyntax
                 && doc.LastError().line == 1,
                 "Лишние символы после ']' -> InvalidSectionSyntax, line=1");

        tr.Check(!doc.LoadFromString("[S]\nKeyWithoutEquals\n")
                 && doc.LastError().code == IniErrorCode::MissingDelimiter
                 && doc.LastError().line == 2,
                 "Строка без '=' -> MissingDelimiter, line=2");

        tr.Check(!doc.LoadFromString("[S]\nA = 1\nB = \"unclosed\n")
                 && doc.LastError().code == IniErrorCode::UnterminatedQuote
                 && doc.LastError().line == 3,
                 "Незакрытая кавычка (strictQuotes=true) -> UnterminatedQuote, line=3");

        tr.Check(!doc.LoadFromString("[S]\nB = \"ok\" extra_text\n")
                 && doc.LastError().code == IniErrorCode::InvalidTrailingChars
                 && doc.LastError().line == 2,
                 "Лишний текст после кавычки (strictQuotes=true) -> InvalidTrailingChars, line=2");

        tr.Check(doc.HasSection("KeepMe") && doc.GetString("KeepMe", "Status") == "Intact",
                 "Сильная гарантия состояния: прежняя секция KeepMe.Status == 'Intact' полностью сохранилась");

        tr.Check(!doc.SetString("Bad[Sec]", "K", "V") && doc.LastError().code == IniErrorCode::InvalidName,
                 "SetString() отклонил секцию с '[' / ']' (InvalidName)");
        tr.Check(!doc.SetString("GoodSec", "Bad=Key", "V") && doc.LastError().code == IniErrorCode::InvalidName,
                 "SetString() отклонил ключ с '=' (InvalidName)");

        tr.EndSuite();
    }

    // =========================================================================
    // ТЕСТ 9: ФАЙЛОВЫЕ И ПОТОКОВЫЕ ОПЕРАЦИИ (АТОМАРНЫЙ SAVE, UTF-8 ПУТИ, STREAM)
    // =========================================================================

    void TestFileAndStreamIO(TestRunner& tr)
    {
        tr.BeginSuite("9. Файловый и потоковый ввод-вывод (atomicSave, Save(), UTF-8 путь, Stream)");

        TempDirGuard tmpDir;
        const std::string utf8File = tmpDir.FileUtf8("конфиг_сервера.ini");

        INIDocument noPathDoc;
        tr.Check(!noPathDoc.Save() && noPathDoc.LastError().code == IniErrorCode::FileOpenFailed,
                 "Save() без предварительного пути возвращает false + FileOpenFailed");

        INIDocument writer;
        writer.SetSectionComments("General", { "Тестовый файл конфигурации" });
        writer.SetString("General", "Title", "Сервер #1");
        writer.SetInt("General", "Port", 7777);
        writer.SetBool("General", "Active", true);

        tr.Check(writer.SaveToFile(utf8File), "SaveToFile() (atomicSave=true) записал UTF-8 файл", &writer.LastError());
        tr.Check(!writer.IsDirty() && writer.FilePath() == utf8File,
                 "После SaveToFile(): IsDirty()==false и FilePath() обновлён");
        tr.Check(!std::filesystem::exists(tmpDir.FilePath("конфиг_сервера.ini.tmp")),
                 "После атомарного сохранения временный файл .tmp не остался на диске");

        INIDocument reader(utf8File);
        tr.Check(!reader.HasError(), "Конструктор INIDocument(utf8File) загрузил файл без ошибок", &reader.LastError());
        tr.Check(reader.GetString("General", "Title") == "Сервер #1"
                 && reader.GetInt("General", "Port") == 7777
                 && reader.GetBool("General", "Active"),
                 "Все значения, загруженные из файла, совпали с записанными");

        reader.SetInt("General", "Port", 8888);
        tr.Check(reader.IsDirty() && reader.Save() && !reader.IsDirty(),
                 "Модификация + Save() перезаписали тот же файл и сбросили IsDirty");

        IniOptions directOpts = reader.Options();
        directOpts.atomicSave = false;
        reader.SetOptions(directOpts);
        reader.SetInt("General", "Port", 9999);
        tr.Check(reader.Save(), "Прямое сохранение (atomicSave=false) выполнено успешно", &reader.LastError());

        INIDocument verify;
        tr.Check(verify.LoadFromFile(utf8File) && verify.GetInt("General", "Port") == 9999,
                 "Повторная загрузка LoadFromFile() подтвердила Port == 9999");

        const std::string missingFile = tmpDir.FileUtf8("does_not_exist_12345.ini");
        tr.Check(!verify.LoadFromFile(missingFile) && verify.LastError().code == IniErrorCode::FileOpenFailed,
                 "LoadFromFile(несуществующий файл) возвращает false + FileOpenFailed");

        std::stringstream ss;
        tr.Check(verify.SaveToStream(ss), "SaveToStream() записал конфигурацию в std::stringstream", &verify.LastError());

        INIDocument fromStream;
        tr.Check(fromStream.LoadFromStream(ss)
                 && fromStream.GetString("General", "Title") == "Сервер #1"
                 && fromStream.GetInt("General", "Port") == 9999,
                 "LoadFromStream() полностью восстановил конфигурацию из потока", &fromStream.LastError());

        tr.EndSuite();
    }

    // =========================================================================
    // ТЕСТ 10: ВСЕ КОДИРОВКИ (UTF-16 LE/BE, UTF-32 LE/BE, CP1251, LATIN-1)
    //          И СИСТЕМНЫЕ WINDOWS INI-ФАЙЛЫ (WmiApRpl.ini / desktop.ini / win.ini)
    // =========================================================================

    void TestEncodingsAndSystemIniFiles(TestRunner& tr)
    {
        tr.BeginSuite("10. Кодировки (UTF-16/UTF-32/CP1251/Latin-1) и системные Windows INI-файлы");

        const std::string sampleAscii = "[info]\r\ndrivername=WmiApRpl\r\n[text]\r\n0_009_NAME=WMI Objects\r\n";

        // 1. UTF-16 LE с BOM (типичный формат WmiApRpl.ini на Windows).
        {
            INIDocument doc;
            tr.Check(doc.LoadFromString(MakeUtf16Ascii(sampleAscii, false, true)),
                     "UTF-16 LE (с BOM) успешно разобран", &doc.LastError());
            tr.Check(doc.DetectedEncoding() == IniEncoding::Utf16Le && doc.GetString("info", "drivername") == "WmiApRpl",
                     "Определена кодировка Utf16Le и прочитан ключ drivername='WmiApRpl'");
        }

        // 2. UTF-16 LE без BOM.
        {
            INIDocument doc;
            tr.Check(doc.LoadFromString(MakeUtf16Ascii(sampleAscii, false, false)),
                     "UTF-16 LE (без BOM) успешно распознан эвристикой и разобран", &doc.LastError());
            tr.Check(doc.DetectedEncoding() == IniEncoding::Utf16Le && doc.GetString("text", "0_009_NAME") == "WMI Objects",
                     "UTF-16 LE без BOM: 0_009_NAME == 'WMI Objects'");
        }

        // 3. UTF-16 BE с BOM и без BOM.
        {
            INIDocument docBom;
            tr.Check(docBom.LoadFromString(MakeUtf16Ascii(sampleAscii, true, true))
                     && docBom.DetectedEncoding() == IniEncoding::Utf16Be
                     && docBom.GetString("info", "drivername") == "WmiApRpl",
                     "UTF-16 BE (с BOM) успешно разобран", &docBom.LastError());

            INIDocument docNoBom;
            tr.Check(docNoBom.LoadFromString(MakeUtf16Ascii(sampleAscii, true, false))
                     && docNoBom.DetectedEncoding() == IniEncoding::Utf16Be
                     && docNoBom.GetString("info", "drivername") == "WmiApRpl",
                     "UTF-16 BE (без BOM) успешно разобран", &docNoBom.LastError());
        }

        // 4. UTF-32 LE и UTF-32 BE с BOM.
        {
            INIDocument docLe;
            tr.Check(docLe.LoadFromString(MakeUtf32Ascii(sampleAscii, false))
                     && docLe.DetectedEncoding() == IniEncoding::Utf32Le
                     && docLe.GetString("info", "drivername") == "WmiApRpl",
                     "UTF-32 LE (с BOM) успешно разобран", &docLe.LastError());

            INIDocument docBe;
            tr.Check(docBe.LoadFromString(MakeUtf32Ascii(sampleAscii, true))
                     && docBe.DetectedEncoding() == IniEncoding::Utf32Be
                     && docBe.GetString("info", "drivername") == "WmiApRpl",
                     "UTF-32 BE (с BOM) успешно разобран", &docBe.LastError());
        }

        // 5. Windows-1251 (CP1251) кириллица: "[Сервер]\r\nИмя=Привет\r\n" в байтах CP1251.
        {
            // "Сервер" = D1 E5 F0 E2 E5 F0, "Имя" = C8 EC FF, "Привет" = CF F0 E8 E2 E5 F2
            const std::string cp1251Raw =
                "[\xD1\xE5\xF0\xE2\xE5\xF0]\r\n"
                "\xC8\xEC\xFF=\xCF\xF0\xE8\xE2\xE5\xF2\r\n\x1A"; // включая DOS EOF 0x1A

            INIDocument doc;
            tr.Check(doc.LoadFromString(cp1251Raw), "Windows-1251 с маркером EOF 0x1A успешно разобран", &doc.LastError());
            tr.Check(doc.DetectedEncoding() == IniEncoding::Windows1251, "Определена кодировка IniEncoding::Windows1251");
            tr.Check(doc.GetString("Сервер", "Имя") == "Привет",
                     "CP1251 кириллица корректно перекодирована в UTF-8: Сервер.Имя == 'Привет'");
        }

        // 6. Latin-1 (ISO-8859-1) через fallbackEncoding = IniEncoding::Latin1: "café" (0xE9).
        {
            IniOptions latOpts;
            latOpts.fallbackEncoding = IniEncoding::Latin1;
            INIDocument doc(latOpts);
            const std::string latin1Raw = "[Cafe]\nName=caf\xE9\n";
            tr.Check(doc.LoadFromString(latin1Raw)
                     && doc.DetectedEncoding() == IniEncoding::Latin1
                     && doc.GetString("Cafe", "Name") == "caf\xC3\xA9",
                     "Latin-1 'caf\\xE9' корректно перекодирован в UTF-8 'café'", &doc.LastError());
        }

        // 7. Сохранение в UTF-16 LE и обратное чтение с диска (включая кириллицу и пути Windows).
        {
            TempDirGuard tmpDir;
            const std::string sysFile = tmpDir.FileUtf8("system_utf16le.ini");

            IniOptions saveOpts;
            saveOpts.saveEncoding = IniEncoding::Utf16Le;
            INIDocument w(saveOpts);
            w.SetString("LocalizedFileNames", "My File [1].lnk", "@%SystemRoot%\\system32\\shell32.dll,-21787");
            w.SetString("Paths", "Search", "C:\\Windows\\System32;C:\\Program Files\\Tools");
            w.SetString("Run", "Cmd", "\"C:\\Program Files\\App\\app.exe\" /silent");
            w.SetString("text", "0_019_NAME", "Объекты производительности WMI");

            tr.Check(w.SaveToFile(sysFile), "Сохранение системного INI в кодировке UTF-16 LE", &w.LastError());

            INIDocument r(sysFile);
            tr.Check(!r.HasError() && r.DetectedEncoding() == IniEncoding::Utf16Le,
                     "Повторное чтение UTF-16 LE файла с диска без ошибок", &r.LastError());
            tr.Check(r.GetString("LocalizedFileNames", "My File [1].lnk") == "@%SystemRoot%\\system32\\shell32.dll,-21787",
                     "Ключ с пробелами, точкой и скобками '[' ']' + обратные слеши прочитаны точно");
            tr.Check(r.GetString("Paths", "Search") == "C:\\Windows\\System32;C:\\Program Files\\Tools",
                     "Точка с запятой ';' внутри пути не обрезана как inline-комментарий");
            tr.Check(r.GetString("Run", "Cmd") == "\"C:\\Program Files\\App\\app.exe\" /silent",
                     "Составная командная строка Windows с кавычками и аргументами прочитана целиком");
            tr.Check(r.GetString("text", "0_019_NAME") == "Объекты производительности WMI",
                     "Кириллица в UTF-16 LE прошла полный цикл сохранения и чтения без потерь");
        }

        // 8. Строки без '=' в секции при allowValuelessKeys = true (формат .inf / системных списков).
        {
            IniOptions infOpts;
            infOpts.allowValuelessKeys = true;
            INIDocument infDoc(infOpts);
            tr.Check(infDoc.LoadFromString("[CopyFiles]\nkernel32.dll\nuser32.dll\n"),
                     "allowValuelessKeys=true: строки без '=' разобраны как ключи с пустым значением", &infDoc.LastError());
            tr.Check(infDoc.HasKey("CopyFiles", "kernel32.dll") && infDoc.HasKey("CopyFiles", "user32.dll"),
                     "Оба ключа kernel32.dll и user32.dll присутствуют в секции CopyFiles");
        }

        tr.EndSuite();
    }

    // =========================================================================
    // ТЕСТ 11: НАГРУЗОЧНЫЙ ТЕСТ (2500 ЗАПИСЕЙ, ПРОИЗВОДИТЕЛЬНОСТЬ И ЦЕЛОСТНОСТЬ)
    // =========================================================================

    void TestLargeConfigStress(TestRunner& tr)
    {
        tr.BeginSuite("11. Нагрузочный тест (50 секций x 50 ключей = 2500 записей)");

        constexpr size_t kSections = 50;
        constexpr size_t kKeys     = 50;

        using Clock = std::chrono::steady_clock;
        const auto t0 = Clock::now();

        INIDocument big;
        for (size_t s = 0; s < kSections; ++s)
        {
            const std::string secName = "Section_" + std::to_string(s);
            for (size_t k = 0; k < kKeys; ++k)
            {
                const std::string keyName = "Key_" + std::to_string(k);
                big.SetInt(secName, keyName, static_cast<int64_t>(s * 1000 + k));
            }
        }

        const auto t1 = Clock::now();
        const std::string serialized = big.SaveToString();
        const auto t2 = Clock::now();

        INIDocument parsed;
        const bool ok = parsed.LoadFromString(serialized);
        const auto t3 = Clock::now();

        const auto buildUs = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
        const auto saveUs  = std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count();
        const auto loadUs  = std::chrono::duration_cast<std::chrono::microseconds>(t3 - t2).count();

        tr.Info("Размер текста: " + std::to_string(serialized.size()) + " байт | заполнение: "
                + std::to_string(buildUs) + " мкс | SaveToString: "
                + std::to_string(saveUs) + " мкс | LoadFromString: "
                + std::to_string(loadUs) + " мкс");

        tr.Check(ok && parsed.SectionCount() == kSections,
                 "Загружено " + std::to_string(parsed.SectionCount()) + "/" + std::to_string(kSections) + " секций",
                 &parsed.LastError());

        size_t mismatches = 0;
        for (size_t s = 0; s < kSections; ++s)
        {
            const std::string secName = "Section_" + std::to_string(s);
            for (size_t k = 0; k < kKeys; ++k)
            {
                const std::string keyName = "Key_" + std::to_string(k);
                const int64_t expected = static_cast<int64_t>(s * 1000 + k);
                if (parsed.GetInt(secName, keyName, -1) != expected)
                    ++mismatches;
            }
        }

        tr.Check(mismatches == 0,
                 "Все " + std::to_string(kSections * kKeys) + " значений совпали без единого расхождения");

        tr.EndSuite();
    }
} // anonymous namespace

void TestDumpAllParameters(TestRunner& tr)
{
    tr.BeginSuite("12. Диагностический дамп Dump() по всем параметрам");

    IniOptions opts;
    opts.caseSensitive       = true;
    opts.allowValuelessKeys  = true;
    opts.fallbackEncoding    = IniEncoding::Latin1;
    opts.saveEncoding        = IniEncoding::Utf16Le;

    INIDocument doc(opts);
    const std::string sample =
        "; global comment\n"
        "RootKey = RootVal\n"
        "[Net] # net section\n"
        "; port comment\n"
        "Port = 8080 # tcp\n"
        "FlagOnly\n"
        "; end of file\n";

    tr.Check(doc.LoadFromString(sample), "LoadFromString() для проверки Dump() успешен");
    doc.SetString("Net", "Host", "localhost");

    const std::string dumpText = doc.Dump();
    tr.Check(!dumpText.empty(), "Dump() возвращает непустой диагностический дамп");
    tr.Check(dumpText.find("DetectedEncoding : Utf8") != std::string::npos, "В дампе отражена кодировка Utf8");
    tr.Check(dumpText.find("IsDirty          : true") != std::string::npos, "В дампе отражён флаг IsDirty == true");
    tr.Check(dumpText.find("caseSensitive            = true") != std::string::npos, "В дампе отражён параметр caseSensitive");
    tr.Check(dumpText.find("allowValuelessKeys       = true") != std::string::npos, "В дампе отражён параметр allowValuelessKeys");
    tr.Check(dumpText.find("fallbackEncoding         = Latin1") != std::string::npos, "В дампе отражён fallbackEncoding");
    tr.Check(dumpText.find("saveEncoding             = Utf16Le") != std::string::npos, "В дампе отражён saveEncoding");
    tr.Check(dumpText.find("<global>") != std::string::npos, "В дампе присутствует глобальная секция <global>");
    tr.Check(dumpText.find("[Net]") != std::string::npos, "В дампе присутствует секция [Net]");
    tr.Check(dumpText.find("Port = \"8080\"") != std::string::npos, "В дампе присутствует ключ Port и его значение");
    tr.Check(dumpText.find("FlagOnly = \"\" (wasQuoted=false)") != std::string::npos, "В дампе отражён ключ без '=' (FlagOnly)");
    tr.Check(dumpText.find("[TrailingComments]") != std::string::npos, "В дампе отражены хвостовые комментарии");
}

int main()
{
    other::utils::InitConsoleUtf8();

    TestRunner tr;
    std::cout << "Запуск набора тестов INIDocument...\n";

    try
    {
        TestBasicStateCopyMove(tr);
        TestParsingStructureBomAndDuplicates(tr);
        TestAllDataTypes(tr);
        TestQuotesEscapingAndRoundTrip(tr);
        TestCommentsPreservation(tr);
        TestIniOptionsModes(tr);
        TestStructureMutationAndRemoval(tr);
        TestErrorsAndStrongGuarantee(tr);
        TestFileAndStreamIO(tr);
        TestEncodingsAndSystemIniFiles(tr);
        TestLargeConfigStress(tr);
        TestDumpAllParameters(tr);
    }
    catch (const std::exception& ex)
    {
        std::cerr << "\n[FATAL EXCEPTION] Неперехваченное std::exception: " << ex.what() << '\n';
        return 1;
    }
    catch (...)
    {
        std::cerr << "\n[FATAL EXCEPTION] Неперехваченное неизвестное исключение.\n";
        return 1;
    }

    return tr.PrintSummary();
}
