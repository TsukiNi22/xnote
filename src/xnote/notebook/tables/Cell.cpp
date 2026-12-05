/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file Cell.cpp

File Description:
##  Cell values of the tables: reading, checking, writing, text and conversion between column types
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/tables/Cell.hpp"
#include "xnote/notebook/Check.hpp"
#include <unordered_set>
#include <string_view>
#include <algorithm>
#include <charconv>
#include <yyjson.h>
#include <cstdlib>
#include <cstdint>
#include <cstddef>
#include <cmath>
#include <ctime>
#include <string>
#include <vector>

namespace {

using xnote::notebook::tables::Cell;
using xnote::notebook::tables::Column;
using xnote::notebook::tables::ColumnType;
using xnote::notebook::tables::Limits;
using xnote::notebook::tables::Value;

constexpr std::size_t PERSON_MAX = 80;

// ---------- Errors ---------- //
[[noreturn]] void refuse(const std::string_view column, const std::string_view rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookTableCell, std::string(column) + ": " + std::string(rule));
}

[[noreturn]] void over(const std::string_view column, const std::string_view rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookLimit, std::string(column) + ": " + std::string(rule));
}

// ---------- Text ---------- //
bool isSpace(const char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v';
}

bool isControl(const char c)
{
    return static_cast<unsigned char>(c) < 0x20 || c == 0x7f;
}

std::string trimmed(const std::string_view text)
{
    std::size_t begin = 0;
    std::size_t end = text.size();

    while (begin < end && isSpace(text[begin])) begin++;
    while (end > begin && isSpace(text[end - 1])) end--;
    return std::string(text.substr(begin, end - begin));
}

// A one-line text: no control character at all
bool oneLine(const std::string_view text)
{
    return std::none_of(text.begin(), text.end(), isControl);
}

// Text cells keep line breaks and tabs, nothing else under 0x20
bool plain(const std::string_view text)
{
    return std::all_of(text.begin(), text.end(), [](const char c) {return !isControl(c) || c == '\n' || c == '\t' || c == '\r';});
}

// Latin-1 (U+00C0 to U+00FF) and Latin Extended-A (U+0100 to U+017F): the letter without its mark
constexpr const char* LATIN1 = "a a a a a a ae c e e e e i i i i d n o o o o o x o u u u u y th ss a a a a a a ae c e e e e i i i i d n o o o o o / o u u u u y th y";
constexpr const char* LATINA = "a a a a a a c c c c c c c c d d d d e e e e e e e e e e g g g g g g g g h h h h i i i i i i i i i i ij ij j j k k k l l l l l l l l l l n n n n n n n n n o o o o o o oe oe r r r r r r s s s s s s s s t t t t t t u u u u u u u u u u u u w w y y y z z z z z z s";

std::string pickToken(const char* table, const std::size_t index)
{
    std::size_t at = 0;

    for (std::size_t i = 0; i < index; i++) {
        while (table[at] != ' ' && table[at] != '\0') at++;
        if (table[at] == ' ') at++;
    }
    std::size_t end = at;
    while (table[end] != ' ' && table[end] != '\0') end++;
    return std::string(table + at, end - at);
}

bool isLower(const char c)
{
    return c >= 'a' && c <= 'z';
}

bool isDigit(const char c)
{
    return c >= '0' && c <= '9';
}

// The id rule of ARCHITECTURE section 6: [A-Za-z0-9._-]{1,128}, not starting with '.'
bool isId(const std::string_view id)
{
    if (id.empty() || id.size() > 128 || id.front() == '.') return false;
    return std::all_of(id.begin(), id.end(), [](const char c) {return isDigit(c) || isLower(c) || (c >= 'A' && c <= 'Z') || c == '.' || c == '_' || c == '-';});
}

// Cut at `max` bytes without splitting a UTF-8 sequence
std::string cut(const std::string_view text, const std::size_t max)
{
    std::size_t end = std::min(text.size(), max);

    while (end > 0 && end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) end--;
    return std::string(text.substr(0, end));
}

std::optional<double> toNumber(const std::string_view raw)
{
    std::string text = trimmed(raw);
    char* end = nullptr;
    double value = 0.0;

    if (text.empty()) return std::nullopt;
    std::replace(text.begin(), text.end(), ',', '.');
    value = std::strtod(text.c_str(), &end);
    if (end != text.c_str() + text.size() || !std::isfinite(value)) return std::nullopt;
    return value;
}

bool isUrl(const std::string_view text)
{
    const bool scheme = text.rfind("http://", 0) == 0 || text.rfind("https://", 0) == 0;

    return scheme && text.size() > 8 && text.size() <= Limits::url && std::none_of(text.begin(), text.end(), [](const char c) {return isControl(c) || c == ' ';});
}

// One short text of a choice: trimmed, one line, within `max` bytes ("" = nothing)
std::string choice(const std::string_view column, const std::string_view raw, const std::size_t max)
{
    const std::string text = trimmed(raw);

    if (!oneLine(text)) refuse(column, "must be one line without control characters");
    if (text.size() > max) over(column, "over " + std::to_string(max) + " bytes");
    return text;
}

Value valueOf(const std::string& text)
{
    Value value;

    if (text.empty()) return value;
    value.kind = Value::Kind::Text;
    value.text = text;
    return value;
}

Value listOf(const std::vector<std::string>& items)
{
    Value value;

    if (items.empty()) return value;
    value.kind = Value::Kind::List;
    value.list = items;
    return value;
}

// The items of a value, as text
std::vector<std::string> itemsOf(const Column& column, const Value& value, const std::string& lang, const xnote::notebook::tables::Labels& labels)
{
    std::vector<std::string> out;

    if (value.kind == Value::Kind::List) {
        for (const std::string& item: value.list) {
            const bool target = column.type == ColumnType::Relation || column.type == ColumnType::File;

            out.push_back(target && labels ? labels(column, item) : item);
        }
    } else if (value.kind != Value::Kind::Empty) {
        const std::string text = Cell::text(column, value, lang, labels);

        if (!text.empty()) out.push_back(text);
    }
    return out;
}

std::vector<std::string> split(const std::string_view text)
{
    std::vector<std::string> out;
    std::size_t from = 0;

    while (from <= text.size()) {
        std::size_t at = text.find(',', from);
        const std::string item = trimmed(text.substr(from, at == std::string_view::npos ? std::string_view::npos : at - from));

        if (!item.empty() && std::find(out.begin(), out.end(), item) == out.end()) out.push_back(item);
        if (at == std::string_view::npos) break;
        from = at + 1;
    }
    return out;
}

}

// ---------- Types ---------- //
std::string xnote::notebook::tables::Cell::typeName(const ColumnType type)
{
    switch (type) {
        case ColumnType::Text: return "text";
        case ColumnType::Number: return "number";
        case ColumnType::Select: return "select";
        case ColumnType::Multiselect: return "multiselect";
        case ColumnType::Person: return "person";
        case ColumnType::Date: return "date";
        case ColumnType::Checkbox: return "checkbox";
        case ColumnType::Rating: return "rating";
        case ColumnType::Url: return "url";
        case ColumnType::Relation: return "relation";
        case ColumnType::File: return "file";
    }
    return "text";
}

std::optional<xnote::notebook::tables::ColumnType> xnote::notebook::tables::Cell::typeOf(const std::string_view name)
{
    for (const ColumnType type: {ColumnType::Text, ColumnType::Number, ColumnType::Select, ColumnType::Multiselect, ColumnType::Person, ColumnType::Date, ColumnType::Checkbox, ColumnType::Rating, ColumnType::Url, ColumnType::Relation, ColumnType::File})
        if (Cell::typeName(type) == name) return type;
    return std::nullopt;
}

bool xnote::notebook::tables::Cell::isChoice(const ColumnType type)
{
    return type == ColumnType::Select || type == ColumnType::Multiselect || type == ColumnType::Person;
}

bool xnote::notebook::tables::Cell::isList(const ColumnType type)
{
    return type == ColumnType::Multiselect || type == ColumnType::Relation || type == ColumnType::File;
}

bool xnote::notebook::tables::Cell::canGroup(const ColumnType type)
{
    return Cell::isChoice(type) || type == ColumnType::Checkbox || type == ColumnType::Rating;
}

bool xnote::notebook::tables::Cell::allows(const ColumnType type, const std::string_view op)
{
    static const std::vector<std::pair<ColumnType, std::vector<std::string_view>>> table = {
        {ColumnType::Text, {"contains", "eq", "neq", "empty", "notempty"}},
        {ColumnType::Number, {"eq", "neq", "gt", "gte", "lt", "lte", "empty", "notempty"}},
        {ColumnType::Select, {"is", "neq", "empty", "notempty"}},
        {ColumnType::Person, {"is", "neq", "empty", "notempty"}},
        {ColumnType::Multiselect, {"has", "hasnot", "empty", "notempty"}},
        {ColumnType::Relation, {"has", "hasnot", "empty", "notempty"}},
        {ColumnType::File, {"has", "hasnot", "empty", "notempty"}},
        {ColumnType::Date, {"is", "before", "after", "empty", "notempty"}},
        {ColumnType::Checkbox, {"is"}},
        {ColumnType::Rating, {"eq", "gt", "gte", "lt", "lte"}},
        {ColumnType::Url, {"contains", "empty", "notempty"}},
    };

    for (const std::pair<ColumnType, std::vector<std::string_view>>& row: table)
        if (row.first == type) return std::find(row.second.begin(), row.second.end(), op) != row.second.end();
    return false;
}

bool xnote::notebook::tables::Cell::allowsSummary(const ColumnType type, const std::string_view summary)
{
    std::vector<std::string_view> list = {"count", "unique", "empty"};

    switch (type) {
        case ColumnType::Number: list = {"sum", "average", "min", "max", "count"}; break;
        case ColumnType::Rating: list = {"average", "count"}; break;
        case ColumnType::Checkbox: list = {"checked"}; break;
        case ColumnType::Date: list = {"earliest", "latest", "count"}; break;
        default: break;
    }
    return summary == "none" || summary == "empty" || std::find(list.begin(), list.end(), summary) != list.end();
}

// ---------- Text ---------- //
std::string xnote::notebook::tables::Cell::fold(const std::string_view text)
{
    std::string out;
    bool space = true; // a leading space is dropped

    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        std::uint32_t code = c;
        std::size_t size = 1;

        if (c >= 0xF0 && i + 3 < text.size()) { size = 4; code = ((c & 0x07u) << 18) | ((static_cast<unsigned char>(text[i + 1]) & 0x3Fu) << 12) | ((static_cast<unsigned char>(text[i + 2]) & 0x3Fu) << 6) | (static_cast<unsigned char>(text[i + 3]) & 0x3Fu);}
        else if (c >= 0xE0 && i + 2 < text.size()) { size = 3; code = ((c & 0x0Fu) << 12) | ((static_cast<unsigned char>(text[i + 1]) & 0x3Fu) << 6) | (static_cast<unsigned char>(text[i + 2]) & 0x3Fu);}
        else if (c >= 0xC0 && i + 1 < text.size()) { size = 2; code = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(text[i + 1]) & 0x3Fu);}
        if (code < 0x80) {
            const char ch = static_cast<char>(code);

            if (isSpace(ch)) {
                if (!space) out.push_back(' ');
                space = true;
            } else {
                out.push_back(ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch + 32) : ch);
                space = false;
            }
        } else if (code >= 0xC0 && code <= 0xFF) {
            out += pickToken(LATIN1, code - 0xC0);
            space = false;
        } else if (code >= 0x100 && code <= 0x17F) {
            out += pickToken(LATINA, code - 0x100);
            space = false;
        } else if (code >= 0x300 && code <= 0x36F) { // a combining mark (decomposed text)
        } else {
            out.append(text.substr(i, size));
            space = false;
        }
        i += size;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

std::string xnote::notebook::tables::Cell::quote(const std::string_view text)
{
    std::string out = "\"";
    static constexpr const char* hex = "0123456789abcdef";

    for (const char c: text) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    out += "\\u00";
                    out.push_back(hex[(static_cast<unsigned char>(c) >> 4) & 0xF]);
                    out.push_back(hex[static_cast<unsigned char>(c) & 0xF]);
                } else out.push_back(c);
        }
    }
    out.push_back('"');
    return out;
}

std::string xnote::notebook::tables::Cell::number(const double value)
{
    char buffer[64];

    if (std::floor(value) == value && std::fabs(value) < 1e15) return std::to_string(static_cast<long long>(value));
    const std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer), value);
    return std::string(buffer, result.ptr);
}

bool xnote::notebook::tables::Cell::isDay(const std::string_view text)
{
    if (!xnote::notebook::Check::isDate(text)) return false;
    const int year = std::stoi(std::string(text.substr(0, 4)));
    const int month = std::stoi(std::string(text.substr(5, 2)));
    const int day = std::stoi(std::string(text.substr(8, 2)));
    static constexpr int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;

    return year >= 1 && day >= 1 && day <= (month == 2 && leap ? 29 : days[month - 1]);
}

std::string xnote::notebook::tables::Cell::today(void)
{
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    char buffer[16];

#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", &local);
    return buffer;
}

// ---------- Values ---------- //
bool xnote::notebook::tables::Cell::isEmpty(const Value& value)
{
    return value.kind == Value::Kind::Empty;
}

xnote::notebook::tables::Value xnote::notebook::tables::Cell::read(yyjson_val* json, const std::string& column)
{
    Value value;

    if (json == nullptr || yyjson_is_null(json)) return value;
    if (yyjson_is_bool(json)) {
        value.kind = Value::Kind::Bool;
        value.flag = yyjson_get_bool(json);
    } else if (yyjson_is_num(json)) {
        value.kind = Value::Kind::Number;
        value.number = yyjson_get_num(json);
        if (!std::isfinite(value.number)) refuse(column, "must be a finite number");
    } else if (yyjson_is_str(json)) {
        value.kind = Value::Kind::Text;
        value.text.assign(yyjson_get_str(json), yyjson_get_len(json));
    } else if (yyjson_is_arr(json)) {
        std::size_t index = 0;
        std::size_t max = 0;
        yyjson_val* item = nullptr;

        value.kind = Value::Kind::List;
        yyjson_arr_foreach(json, index, max, item) {
            if (!yyjson_is_str(item)) refuse(column, "a list holds texts only");
            if (index >= Limits::list * 4) over(column, "over " + std::to_string(Limits::list) + " values");
            value.list.emplace_back(yyjson_get_str(item), yyjson_get_len(item));
        }
    } else if (yyjson_is_obj(json)) {
        std::size_t index = 0;
        std::size_t max = 0;
        yyjson_val* key = nullptr;
        yyjson_val* item = nullptr;

        value.kind = Value::Kind::Lang;
        yyjson_obj_foreach(json, index, max, key, item) {
            if (!yyjson_is_str(item)) refuse(column, "a text by language holds texts only");
            value.langs[std::string(yyjson_get_str(key), yyjson_get_len(key))] = std::string(yyjson_get_str(item), yyjson_get_len(item));
        }
    }
    return value;
}

xnote::notebook::tables::Value xnote::notebook::tables::Cell::check(const Column& column, const Value& value, const bool title)
{
    const std::string& name = column.id;
    Value out;

    if (value.kind == Value::Kind::Empty) return out;
    switch (column.type) {
        case ColumnType::Text: {
            const std::size_t max = title ? Limits::title : Limits::text;

            if (value.kind == Value::Kind::Text) {
                const std::string text = trimmed(value.text);

                if (text.size() > max) over(name, "over " + std::to_string(max) + " bytes");
                if (title ? !oneLine(text) : !plain(text)) refuse(name, title ? "the title is one line" : "control characters are not allowed");
                return valueOf(text);
            }
            if (value.kind != Value::Kind::Lang) refuse(name, "must be a text");
            if (value.langs.size() > xnote::notebook::Limits::languages) over(name, "over " + std::to_string(xnote::notebook::Limits::languages) + " languages");
            out.kind = Value::Kind::Lang;
            for (const std::pair<const std::string, std::string>& entry: value.langs) {
                const std::string text = trimmed(entry.second);

                if (!xnote::notebook::Check::isLang(entry.first)) refuse(name, "language codes are 2 or 3 lower case letters");
                if (text.size() > max) over(name, "over " + std::to_string(max) + " bytes");
                if (title ? !oneLine(text) : !plain(text)) refuse(name, title ? "the title is one line" : "control characters are not allowed");
                if (!text.empty()) out.langs[entry.first] = text;
            }
            if (out.langs.empty()) return Value();
            return out;
        }
        case ColumnType::Number:
            if (value.kind != Value::Kind::Number) refuse(name, "must be a number");
            return value;
        case ColumnType::Select:
        case ColumnType::Person: {
            if (value.kind != Value::Kind::Text) refuse(name, "must be a text");
            return valueOf(choice(name, value.text, column.type == ColumnType::Person ? PERSON_MAX : Limits::choice));
        }
        case ColumnType::Multiselect: {
            if (value.kind != Value::Kind::List) refuse(name, "must be a list of texts");
            std::vector<std::string> items;

            for (const std::string& item: value.list) {
                const std::string text = choice(name, item, Limits::choice);

                if (!text.empty() && std::find(items.begin(), items.end(), text) == items.end()) items.push_back(text);
            }
            if (items.size() > Limits::list) over(name, "over " + std::to_string(Limits::list) + " values");
            return listOf(items);
        }
        case ColumnType::Date: {
            if (value.kind != Value::Kind::Text) refuse(name, "must be a date YYYY-MM-DD");
            const std::string text = trimmed(value.text);

            if (text.empty()) return Value();
            if (!Cell::isDay(text)) refuse(name, "must be a date YYYY-MM-DD");
            return valueOf(text);
        }
        case ColumnType::Checkbox:
            if (value.kind != Value::Kind::Bool) refuse(name, "must be true or false");
            if (!value.flag) return Value();
            return value;
        case ColumnType::Rating:
            if (value.kind != Value::Kind::Number || value.number != std::floor(value.number) || value.number < 0 || value.number > 5) refuse(name, "must be a whole number from 0 to 5");
            if (value.number == 0) return Value();
            return value;
        case ColumnType::Url: {
            if (value.kind != Value::Kind::Text) refuse(name, "must be a link starting with http:// or https://");
            const std::string text = trimmed(value.text);

            if (text.empty()) return Value();
            if (!isUrl(text)) refuse(name, "must be a link starting with http:// or https://, without space");
            return valueOf(text);
        }
        case ColumnType::Relation:
        case ColumnType::File: {
            if (value.kind != Value::Kind::List) refuse(name, "must be a list of record ids");
            std::vector<std::string> items;
            const std::string prefix = column.type == ColumnType::Relation && column.target != "pages" ? column.target + "." : "";

            for (const std::string& item: value.list) {
                if (!isId(item)) refuse(name, "'" + cut(item, 40) + "' is not a record id");
                if (!prefix.empty() && item.rfind(prefix, 0) != 0) refuse(name, "'" + cut(item, 40) + "' is not a row of the table " + column.target);
                if (std::find(items.begin(), items.end(), item) == items.end()) items.push_back(item);
            }
            if (items.size() > Limits::list) over(name, "over " + std::to_string(Limits::list) + " values");
            return listOf(items);
        }
    }
    return out;
}

std::string xnote::notebook::tables::Cell::json(const Value& value)
{
    std::string out;

    switch (value.kind) {
        case Value::Kind::Empty: return "null";
        case Value::Kind::Bool: return value.flag ? "true" : "false";
        case Value::Kind::Number: return Cell::number(value.number);
        case Value::Kind::Text: return Cell::quote(value.text);
        case Value::Kind::List:
            out = "[";
            for (std::size_t i = 0; i < value.list.size(); i++) out += (i == 0 ? "" : ",") + Cell::quote(value.list[i]);
            return out + "]";
        case Value::Kind::Lang: {
            bool first = true;

            out = "{";
            for (const std::pair<const std::string, std::string>& entry: value.langs) {
                out += (first ? "" : ",") + Cell::quote(entry.first) + ":" + Cell::quote(entry.second);
                first = false;
            }
            return out + "}";
        }
    }
    return "null";
}

std::string xnote::notebook::tables::Cell::text(const Column& column, const Value& value, const std::string& lang, const xnote::notebook::tables::Labels& labels)
{
    std::string out;

    switch (value.kind) {
        case Value::Kind::Empty: return "";
        case Value::Kind::Bool: return value.flag ? "true" : "";
        case Value::Kind::Number: return Cell::number(value.number);
        case Value::Kind::Text: return value.text;
        case Value::Kind::Lang: {
            const auto found = value.langs.find(lang);

            if (found != value.langs.end()) return found->second;
            return value.langs.empty() ? "" : value.langs.begin()->second;
        }
        case Value::Kind::List:
            for (const std::string& item: itemsOf(column, value, lang, labels)) out += (out.empty() ? "" : ", ") + item;
            return out;
    }
    return out;
}

xnote::notebook::tables::Value xnote::notebook::tables::Cell::convert(const Column& from, const Value& value, const Column& to, const std::string& lang, const xnote::notebook::tables::Labels& labels, const xnote::notebook::tables::Resolver& resolver, bool& lost)
{
    std::vector<std::string> items;
    std::string text;

    lost = false;
    if (value.kind == Value::Kind::Empty) return Value();
    if (to.type == ColumnType::Text && from.type == ColumnType::Text) return value;
    // The text of the old value, and its items
    if (from.type == ColumnType::Checkbox) items = value.flag ? std::vector<std::string>{"true"} : std::vector<std::string>{};
    else items = itemsOf(from, value, lang, labels);
    for (std::size_t i = 0; i < items.size(); i++) text += (i == 0 ? "" : ", ") + items[i];
    if (items.empty()) return Value();
    const bool many = items.size() > 1 && (from.type == ColumnType::Multiselect || from.type == ColumnType::Relation || from.type == ColumnType::File);
    Value out;

    switch (to.type) {
        case ColumnType::Text:
            out = valueOf(cut(text, Limits::text));
            lost = text.size() > Limits::text;
            break;
        case ColumnType::Number: {
            std::optional<double> number = from.type == ColumnType::Checkbox ? std::optional<double>(1.0) : toNumber(text);

            if (number) {
                out.kind = Value::Kind::Number;
                out.number = *number;
            }
            lost = !number;
            break;
        }
        case ColumnType::Rating: {
            const std::optional<double> number = toNumber(text);

            if (number && *number == std::floor(*number) && *number > 0 && *number <= 5) {
                out.kind = Value::Kind::Number;
                out.number = *number;
            } else lost = !(number && *number == 0);
            break;
        }
        case ColumnType::Date: {
            const std::string day = text.size() >= 10 ? text.substr(0, 10) : text;
            const bool iso = text.size() == 10 || (text.size() > 10 && (text[10] == 'T' || text[10] == ' '));

            if (iso && Cell::isDay(day)) out = valueOf(day);
            else lost = true;
            break;
        }
        case ColumnType::Url:
            if (isUrl(trimmed(text))) out = valueOf(trimmed(text));
            else lost = true;
            break;
        case ColumnType::Checkbox: {
            const std::string folded = Cell::fold(text);

            if (folded != "false" && folded != "0" && folded != "no" && folded != "non" && folded != "off" && !folded.empty()) {
                out.kind = Value::Kind::Bool;
                out.flag = true;
            }
            lost = true; // the text itself is gone
            if (from.type == ColumnType::Checkbox) lost = false;
            break;
        }
        case ColumnType::Select:
        case ColumnType::Person: {
            std::string first = items.front();

            std::replace_if(first.begin(), first.end(), isControl, ' ');
            first = cut(trimmed(first), to.type == ColumnType::Person ? PERSON_MAX : Limits::choice);
            out = valueOf(first);
            lost = many || out.kind == Value::Kind::Empty;
            break;
        }
        case ColumnType::Multiselect: {
            std::vector<std::string> list = from.type == ColumnType::Multiselect || from.type == ColumnType::Relation || from.type == ColumnType::File ? items : split(text);
            std::vector<std::string> kept;

            for (std::string& item: list) {
                std::replace_if(item.begin(), item.end(), isControl, ' ');
                item = cut(trimmed(item), Limits::choice);
                if (!item.empty() && std::find(kept.begin(), kept.end(), item) == kept.end() && kept.size() < Limits::list) kept.push_back(item);
            }
            out = listOf(kept);
            lost = kept.size() < list.size() && from.type != ColumnType::Text;
            break;
        }
        case ColumnType::Relation:
        case ColumnType::File: {
            const std::vector<std::string> list = from.type == to.type ? value.list : (from.type == ColumnType::Multiselect ? value.list : split(text));
            std::vector<std::string> kept;

            for (const std::string& item: list) {
                const std::optional<std::string> id = resolver ? resolver(to, item) : std::nullopt;

                if (id && std::find(kept.begin(), kept.end(), *id) == kept.end() && kept.size() < Limits::list) kept.push_back(*id);
            }
            out = listOf(kept);
            lost = kept.size() < list.size();
            break;
        }
    }
    if (out.kind == Value::Kind::Empty) lost = true;
    return out;
}
