/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file Check.cpp

File Description:
##  Validation of the records of the Notebook: limits, fields, content languages, author names
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/Check.hpp"
#include "xnote/notebook/Media.hpp"
#include <unordered_set>
#include <string_view>
#include <algorithm>
#include <yyjson.h>
#include <utility>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>
#include <ctime>

namespace {

using xnote::notebook::Limits;

// ---------- Errors ---------- //
[[noreturn]] void invalid(const std::string_view path, const std::string_view rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookInvalid, std::string(path) + ": " + std::string(rule));
}

[[noreturn]] void limit(const std::string_view path, const std::string_view rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookLimit, std::string(path) + ": " + std::string(rule));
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

bool hasControl(const std::string_view text)
{
    return std::any_of(text.begin(), text.end(), isControl);
}

// Cut at `max` bytes without splitting a UTF-8 sequence
std::string cut(const std::string_view text, const std::size_t max)
{
    std::size_t end = std::min(text.size(), max);

    while (end > 0 && end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) end--;
    return std::string(text.substr(0, end));
}

// ---------- JSON ---------- //
// The JSON as sent (read only) and its mutable copy (written back)
class Work {
    private:
        yyjson_doc* _in = nullptr;
        yyjson_mut_doc* _out = nullptr;

    public:
        yyjson_mut_val* root = nullptr;

        std::string write(void) const
        {
            std::size_t len = 0;
            char* text = yyjson_mut_write(this->_out, YYJSON_WRITE_NOFLAG, &len);
            std::string result;

            if (text == nullptr) invalid("data", "cannot be written");
            result.assign(text, len);
            std::free(text);
            return result;
        }

        Work& operator=(const Work& other) = delete;
        Work(const Work& other) = delete;

        explicit Work(const std::string_view json)
        {
            if (json.size() > Limits::json) limit("data", "over " + std::to_string(Limits::json) + " bytes");
            // Depth: counted on the text, outside strings (a parser must not be fed a deep tree)
            std::size_t depth = 0;
            bool text = false;
            for (std::size_t i = 0; i < json.size(); i++) {
                const char c = json[i];
                if (text) {
                    if (c == '\\') i++;
                    else if (c == '"') text = false;
                } else if (c == '"') {
                    text = true;
                } else if (c == '{' || c == '[') {
                    if (++depth > Limits::depth) limit("data", "nested over " + std::to_string(Limits::depth) + " levels");
                } else if ((c == '}' || c == ']') && depth > 0) {
                    depth--;
                }
            }
            this->_in = yyjson_read(json.data(), json.size(), YYJSON_READ_NOFLAG);
            if (this->_in == nullptr) invalid("data", "not valid JSON");
            if (!yyjson_is_obj(yyjson_doc_get_root(this->_in))) {
                yyjson_doc_free(this->_in);
                invalid("data", "must be a JSON object");
            }
            this->_out = yyjson_doc_mut_copy(this->_in, nullptr);
            if (this->_out == nullptr) {
                yyjson_doc_free(this->_in);
                limit("data", "out of memory");
            }
            this->root = yyjson_mut_doc_get_root(this->_out);
        }

        ~Work()
        {
            yyjson_mut_doc_free(this->_out);
            yyjson_doc_free(this->_in);
        }

        yyjson_mut_doc* doc(void) const {return this->_out;};
};

void put(const Work& work, yyjson_mut_val* object, const char* key, yyjson_mut_val* value)
{
    yyjson_mut_obj_put(object, yyjson_mut_strcpy(work.doc(), key), value);
}

void putString(const Work& work, yyjson_mut_val* object, const char* key, const std::string& value)
{
    put(work, object, key, yyjson_mut_strncpy(work.doc(), value.data(), value.size()));
}

// A string member: missing -> nullopt, another type -> NotebookInvalid
bool getString(yyjson_mut_val* object, const char* key, const std::string& path, std::string& out)
{
    yyjson_mut_val* value = yyjson_mut_obj_get(object, key);

    if (value == nullptr || yyjson_mut_is_null(value)) return false;
    if (!yyjson_mut_is_str(value)) invalid(path, "must be a string");
    out.assign(yyjson_mut_get_str(value), yyjson_mut_get_len(value));
    return true;
}

// A text with its size limit (bytes)
std::string text(yyjson_mut_val* object, const char* key, const std::string& path, const std::size_t max, const bool trim)
{
    std::string value;

    if (!getString(object, key, path, value)) return {};
    if (trim) value = trimmed(value);
    if (value.size() > max) limit(path, "over " + std::to_string(max) + " bytes");
    return value;
}

std::string line(yyjson_mut_val* object, const char* key, const std::string& path, const std::size_t max)
{
    const std::string value = text(object, key, path, max, true);

    if (hasControl(value)) invalid(path, "no line break or control character");
    return value;
}

void boolean(yyjson_mut_val* object, const char* key, const std::string& path)
{
    yyjson_mut_val* value = yyjson_mut_obj_get(object, key);

    if (value != nullptr && !yyjson_mut_is_bool(value)) invalid(path, "must be true or false");
}

void date(yyjson_mut_val* object, const char* key, const std::string& path, const bool null)
{
    yyjson_mut_val* value = yyjson_mut_obj_get(object, key);

    if (value == nullptr || (null && yyjson_mut_is_null(value))) return;
    if (!yyjson_mut_is_str(value) || !xnote::notebook::Check::isDate(std::string_view(yyjson_mut_get_str(value), yyjson_mut_get_len(value)))) invalid(path, "must be a date YYYY-MM-DD");
}

void integer(yyjson_mut_val* object, const char* key, const std::string& path, const std::int64_t min, const std::int64_t max)
{
    yyjson_mut_val* value = yyjson_mut_obj_get(object, key);

    if (value == nullptr || yyjson_mut_is_null(value)) return;
    if (!yyjson_mut_is_int(value)) invalid(path, "must be an integer");
    if (yyjson_mut_get_sint(value) < min || yyjson_mut_get_sint(value) > max) invalid(path, "must be from " + std::to_string(min) + " to " + std::to_string(max));
}

// A list of short texts, each cleaned by `clean` (empty ones dropped, doubles dropped), written back as an array
std::vector<std::string> strings(const Work& work, yyjson_mut_val* object, const char* key, const std::string& path, const std::size_t count, const std::size_t size, const bool tag)
{
    std::vector<std::string> out;
    yyjson_mut_val* list = yyjson_mut_obj_get(object, key);

    if (list == nullptr || yyjson_mut_is_null(list)) return out;
    if (!yyjson_mut_is_arr(list)) invalid(path, "must be a list of texts");
    std::unordered_set<std::string> seen;
    std::size_t index = 0;
    std::size_t max = 0;
    yyjson_mut_val* item = nullptr;

    yyjson_mut_arr_foreach(list, index, max, item) {
        if (!yyjson_mut_is_str(item)) invalid(path + "[" + std::to_string(index) + "]", "must be a text");
        std::string value(yyjson_mut_get_str(item), yyjson_mut_get_len(item));
        value = tag ? trimmed(value) : xnote::notebook::Check::name(value);
        if (tag) while (value.starts_with('#')) value.erase(0, 1);
        if (value.empty() || hasControl(value)) {
            if (tag && !value.empty()) invalid(path + "[" + std::to_string(index) + "]", "no control character");
            continue;
        }
        if (value.size() > size) limit(path + "[" + std::to_string(index) + "]", "over " + std::to_string(size) + " bytes");
        if (seen.insert(value).second) out.push_back(value);
        if (out.size() > count) limit(path, "over " + std::to_string(count) + " items");
    }
    yyjson_mut_val* array = yyjson_mut_arr(work.doc());
    for (const std::string& value: out) yyjson_mut_arr_add_strncpy(work.doc(), array, value.data(), value.size());
    put(work, object, key, array);
    return out;
}

void tags(const Work& work, const std::string& path)
{
    (void)strings(work, work.root, "tags", path + ".tags", Limits::tags, Limits::tag, true);
}

// ---------- Bodies in the content languages ---------- //
void bodies(const Work& work, const std::size_t max)
{
    yyjson_mut_val* root = work.root;
    std::string value;

    if (!getString(root, "body", "body", value)) value.clear();
    if (value.size() > max) limit("body", "over " + std::to_string(max) + " bytes");
    putString(work, root, "body", value);
}

// A translated member of a kind: its key, its size limit and whether it is one line
struct Member {
    const char* name;
    std::size_t max;
    bool line;
};

// `lang` (the source language, `fallback` when missing) and `tr` ({lang: {members}}); a translation with nothing in it is dropped.
// `key`: the member that must not be empty for a translation to be kept (nullptr: any member)
void languages(const Work& work, const std::vector<Member>& members, const char* key, const std::string_view fallback)
{
    yyjson_mut_val* root = work.root;
    std::string source(fallback);

    if (getString(root, "lang", "lang", source)) source = trimmed(source);
    if (!xnote::notebook::Check::isLang(source)) invalid("lang", "must be a language code of 2 or 3 lower case letters");
    putString(work, root, "lang", source);

    yyjson_mut_val* tr = yyjson_mut_obj_get(root, "tr");
    if (tr == nullptr || yyjson_mut_is_null(tr)) {
        yyjson_mut_obj_remove_str(root, "tr");
        return;
    }
    if (!yyjson_mut_is_obj(tr)) invalid("tr", "must be an object of languages");
    yyjson_mut_val* clean = yyjson_mut_obj(work.doc());
    std::size_t index = 0;
    std::size_t max = 0;
    yyjson_mut_val* name = nullptr;
    yyjson_mut_val* entry = nullptr;
    std::size_t kept = 0;

    yyjson_mut_obj_foreach(tr, index, max, name, entry) {
        const std::string lang(yyjson_mut_get_str(name), yyjson_mut_get_len(name));
        const std::string path = "tr." + lang;

        if (!xnote::notebook::Check::isLang(lang)) invalid("tr", "the key '" + cut(lang, 16) + "' is not a language code");
        if (!yyjson_mut_is_obj(entry)) invalid(path, "must be an object of the translated members");
        std::vector<std::pair<const char*, std::string>> values;
        bool filled = key == nullptr;
        for (const Member& member: members) {
            const std::string value = member.line ? line(entry, member.name, path + "." + member.name, member.max) : text(entry, member.name, path + "." + member.name, member.max, false);

            if (key != nullptr && std::string_view(key) == member.name) filled = !trimmed(value).empty();
            if (key == nullptr && !trimmed(value).empty()) filled = true;
            if (!value.empty() && !trimmed(value).empty()) values.emplace_back(member.name, value);
        }
        if (lang == source || !filled) continue; // no translation: the record falls back to its source
        if (++kept + 1 > Limits::languages) limit("tr", "over " + std::to_string(Limits::languages - 1) + " translations");
        yyjson_mut_val* item = yyjson_mut_obj(work.doc());
        for (const std::pair<const char*, std::string>& value: values) putString(work, item, value.first, value.second);
        yyjson_mut_obj_add(clean, yyjson_mut_strncpy(work.doc(), lang.data(), lang.size()), item);
    }
    if (kept == 0) yyjson_mut_obj_remove_str(root, "tr");
    else put(work, root, "tr", clean);
}

const std::vector<Member> pageMembers = {{"title", Limits::title, true}, {"body", Limits::body, false}};

// ---------- Values of the new kinds ---------- //
bool isTime(const std::string_view text)
{
    if (text.size() != 5 || text[2] != ':') return false;
    for (const std::size_t i: {0u, 1u, 3u, 4u})
        if (text[i] < '0' || text[i] > '9') return false;
    return (text[0] - '0') * 10 + (text[1] - '0') < 24 && (text[3] - '0') * 10 + (text[4] - '0') < 60;
}

bool isId(const std::string_view id)
{
    if (id.empty() || id.size() > 128 || id.front() == '.') return false;
    return std::all_of(id.begin(), id.end(), [](const char c) {return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';});
}

// The string of a member, empty when missing or not a string
std::string read(yyjson_mut_val* object, const char* key)
{
    yyjson_mut_val* value = yyjson_mut_obj_get(object, key);

    return value != nullptr && yyjson_mut_is_str(value) ? std::string(yyjson_mut_get_str(value), yyjson_mut_get_len(value)) : std::string();
}

// A member that is an empty text counts as missing (the POC forms send "")
void blank(yyjson_mut_val* object, const char* key)
{
    if (trimmed(read(object, key)).empty() && yyjson_mut_is_str(yyjson_mut_obj_get(object, key))) yyjson_mut_obj_remove_str(object, key);
}

void timeOf(yyjson_mut_val* object, const char* key)
{
    blank(object, key);
    yyjson_mut_val* value = yyjson_mut_obj_get(object, key);
    if (value == nullptr || yyjson_mut_is_null(value)) {
        yyjson_mut_obj_remove_str(object, key);
        return;
    }
    if (!yyjson_mut_is_str(value) || !isTime(std::string_view(yyjson_mut_get_str(value), yyjson_mut_get_len(value)))) invalid(key, "must be a time HH:MM");
}

// A text member put back trimmed, removed when empty
void optional(const Work& work, const char* key, const std::size_t max, const bool oneLine)
{
    const std::string value = oneLine ? line(work.root, key, key, max) : text(work.root, key, key, max, true);

    if (value.empty()) yyjson_mut_obj_remove_str(work.root, key);
    else putString(work, work.root, key, value);
}

// A list of record ids (200 at most, doubles dropped)
void ids(const Work& work, const char* key)
{
    yyjson_mut_val* list = yyjson_mut_obj_get(work.root, key);

    if (list == nullptr || yyjson_mut_is_null(list)) {
        yyjson_mut_obj_remove_str(work.root, key);
        return;
    }
    if (!yyjson_mut_is_arr(list)) invalid(key, "must be a list of record ids");
    std::unordered_set<std::string> seen;
    yyjson_mut_val* clean = yyjson_mut_arr(work.doc());
    std::size_t index = 0;
    std::size_t max = 0;
    yyjson_mut_val* item = nullptr;

    yyjson_mut_arr_foreach(list, index, max, item) {
        if (!yyjson_mut_is_str(item)) invalid(std::string(key) + "[" + std::to_string(index) + "]", "must be a record id");
        const std::string id(yyjson_mut_get_str(item), yyjson_mut_get_len(item));

        if (!isId(id)) invalid(std::string(key) + "[" + std::to_string(index) + "]", "not a record id");
        if (!seen.insert(id).second) continue;
        if (seen.size() > 200) limit(key, "over 200 ids");
        yyjson_mut_arr_add_strncpy(work.doc(), clean, id.data(), id.size());
    }
    put(work, work.root, key, clean);
}

// The host of an http(s) URL, lower case without "www." and port; empty when the URL is not one
std::string hostOf(const std::string_view url)
{
    std::size_t from = 0;

    if (url.starts_with("https://")) from = 8;
    else if (url.starts_with("http://")) from = 7;
    else return {};
    std::size_t end = url.find_first_of("/?#", from);
    std::string host(url.substr(from, end == std::string_view::npos ? std::string_view::npos : end - from));
    const std::size_t at = host.rfind('@');

    if (at != std::string::npos) host.erase(0, at + 1);
    const std::size_t colon = host.rfind(':');
    if (colon != std::string::npos && host.find(']') == std::string::npos) host.erase(colon);
    std::transform(host.begin(), host.end(), host.begin(), [](const char c) {return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;});
    if (host.starts_with("www.")) host.erase(0, 4);
    if (host.empty() || host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-[]:") != std::string::npos) return {};
    return host;
}

// A text or a {lang: text} object (the templates): cleaned, empty entries dropped
void localized(const Work& work, const char* key, const std::size_t max, const bool required, const bool trim)
{
    yyjson_mut_val* value = yyjson_mut_obj_get(work.root, key);

    if (value == nullptr || yyjson_mut_is_null(value)) {
        if (required) invalid(key, "is required");
        yyjson_mut_obj_remove_str(work.root, key);
        return;
    }
    if (yyjson_mut_is_str(value)) {
        std::string body(yyjson_mut_get_str(value), yyjson_mut_get_len(value));

        if (trim) body = trimmed(body);
        if (body.size() > max) limit(key, "over " + std::to_string(max) + " bytes");
        if (trim && hasControl(body)) invalid(key, "no line break or control character");
        if (trimmed(body).empty()) {
            if (required) invalid(key, "is required");
            yyjson_mut_obj_remove_str(work.root, key);
            return;
        }
        putString(work, work.root, key, body);
        return;
    }
    if (!yyjson_mut_is_obj(value)) invalid(key, "must be a text or an object of texts by language");
    yyjson_mut_val* clean = yyjson_mut_obj(work.doc());
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_mut_val* name = nullptr;
    yyjson_mut_val* entry = nullptr;
    std::size_t kept = 0;

    yyjson_mut_obj_foreach(value, index, count, name, entry) {
        const std::string lang(yyjson_mut_get_str(name), yyjson_mut_get_len(name));
        const std::string path = std::string(key) + "." + lang;

        if (!xnote::notebook::Check::isLang(lang)) invalid(key, "the key '" + cut(lang, 16) + "' is not a language code");
        if (!yyjson_mut_is_str(entry)) invalid(path, "must be a text");
        std::string body(yyjson_mut_get_str(entry), yyjson_mut_get_len(entry));

        if (trim) body = trimmed(body);
        if (body.size() > max) limit(path, "over " + std::to_string(max) + " bytes");
        if (trim && hasControl(body)) invalid(path, "no line break or control character");
        if (trimmed(body).empty()) continue;
        if (++kept > Limits::languages) limit(key, "over " + std::to_string(Limits::languages) + " languages");
        yyjson_mut_obj_add(clean, yyjson_mut_strncpy(work.doc(), lang.data(), lang.size()), yyjson_mut_strncpy(work.doc(), body.data(), body.size()));
    }
    if (kept == 0) {
        if (required) invalid(key, "is required");
        yyjson_mut_obj_remove_str(work.root, key);
        return;
    }
    put(work, work.root, key, clean);
}

} // namespace

// ---------- Values ---------- //
std::string xnote::notebook::Check::name(const std::string_view raw)
{
    std::string out;
    bool space = false;

    for (const char c: raw) {
        if (isSpace(c) || isControl(c)) {
            space = !out.empty();
            continue;
        }
        if (space) out.push_back(' ');
        space = false;
        out.push_back(c);
    }
    return cut(out, Limits::name);
}

xnote::storage::Author xnote::notebook::Check::author(const std::string_view name, const bool ai)
{
    xnote::storage::Author out;
    const std::string clean = Check::name(name);

    if (!clean.empty()) out.name = clean;
    out.ai = ai;
    return out;
}

bool xnote::notebook::Check::isDate(const std::string_view text)
{
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') return false;
    for (const std::size_t i: {0u, 1u, 2u, 3u, 5u, 6u, 8u, 9u})
        if (text[i] < '0' || text[i] > '9') return false;
    const int year = (text[0] - '0') * 1000 + (text[1] - '0') * 100 + (text[2] - '0') * 10 + (text[3] - '0');
    const int month = (text[5] - '0') * 10 + (text[6] - '0');
    const int day = (text[8] - '0') * 10 + (text[9] - '0');
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    const int days[12] = {31, leap ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    return year >= 1 && month >= 1 && month <= 12 && day >= 1 && day <= days[month - 1];
}

bool xnote::notebook::Check::isLang(const std::string_view text)
{
    return (text.size() == 2 || text.size() == 3) && std::all_of(text.begin(), text.end(), [](const char c) {return c >= 'a' && c <= 'z';});
}

// ---------- Kinds ---------- //
std::string xnote::notebook::Check::normalize(const std::string_view kind, const std::string_view json, const xnote::storage::Author& author, const std::string_view defaultLang)
{
    if (kind == "pages") return Check::page(json, author, defaultLang);
    if (kind == "journal") return Check::journal(json, defaultLang);
    if (kind == "tasks") return Check::task(json, defaultLang);
    if (kind == "calendar") return Check::calendar(json, defaultLang);
    if (kind == "bookmarks") return Check::bookmark(json, defaultLang);
    if (kind == "snippets") return Check::snippet(json, defaultLang);
    if (kind == "templates") return Check::templ(json);
    if (kind == "media") return Media::check(json);
    if (kind == "tables" || kind == "rows") return Check::other(json); // written through notebook::tables::Tables, which checks them
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookUnknownKind, std::string(kind.substr(0, 32)));
}

std::string xnote::notebook::Check::page(const std::string_view json, const xnote::storage::Author& author, const std::string_view defaultLang)
{
    const Work work(json);
    yyjson_mut_val* root = work.root;
    const std::string title = line(root, "title", "title", Limits::title);

    if (title.empty()) invalid("title", "is required");
    putString(work, root, "title", title);
    putString(work, root, "folder", line(root, "folder", "folder", Limits::folder));
    putString(work, root, "template", line(root, "template", "template", Limits::templateId));
    if (text(root, "template", "template", Limits::templateId, true).empty()) yyjson_mut_obj_remove_str(root, "template");
    bodies(work, Limits::body);
    tags(work, "page");
    boolean(root, "pinned", "pinned");
    date(root, "created", "created", false);
    date(root, "updated", "updated", false);
    // Author: the names of the page; the writer when it has none yet
    std::vector<std::string> names = strings(work, root, "authors", "authors", Limits::authors, Limits::name, false);
    if (names.empty()) {
        yyjson_mut_val* array = yyjson_mut_arr(work.doc());
        const std::string writer = Check::name(author.name).empty() ? std::string("user") : Check::name(author.name);
        yyjson_mut_arr_add_strncpy(work.doc(), array, writer.data(), writer.size());
        put(work, root, "authors", array);
    }
    languages(work, pageMembers, "body", defaultLang);
    return work.write();
}

std::string xnote::notebook::Check::journal(const std::string_view json, const std::string_view defaultLang)
{
    const Work work(json);
    yyjson_mut_val* root = work.root;
    yyjson_mut_val* day = yyjson_mut_obj_get(root, "date");

    if (day == nullptr) invalid("date", "is required");
    date(root, "date", "date", false);
    bodies(work, Limits::journalBody);
    integer(root, "mood", "mood", 0, 5);
    tags(work, "journal");
    ids(work, "tasks");
    ids(work, "events");
    languages(work, {{"body", Limits::journalBody, false}}, "body", defaultLang);
    return work.write();
}

std::string xnote::notebook::Check::task(const std::string_view json, const std::string_view defaultLang)
{
    const Work work(json);
    yyjson_mut_val* root = work.root;
    const std::string title = line(root, "title", "title", 500);

    if (title.empty()) invalid("title", "is required");
    putString(work, root, "title", title);
    boolean(root, "done", "done");
    integer(root, "priority", "priority", 1, 3);
    if (yyjson_mut_obj_get(root, "priority") == nullptr || yyjson_mut_is_null(yyjson_mut_obj_get(root, "priority"))) put(work, root, "priority", yyjson_mut_sint(work.doc(), 2));
    blank(root, "due");
    date(root, "due", "due", true);
    blank(root, "doneAt");
    date(root, "doneAt", "doneAt", true);
    yyjson_mut_val* done = yyjson_mut_obj_get(root, "done");
    if (done != nullptr && yyjson_mut_is_true(done)) {
        if (read(root, "doneAt").empty()) putString(work, root, "doneAt", Check::today());
    } else {
        yyjson_mut_obj_remove_str(root, "doneAt");
    }
    optional(work, "page", Limits::title, true);
    optional(work, "note", 64u << 10, false);
    tags(work, "task");
    languages(work, {{"title", 500, true}, {"note", 64u << 10, false}}, nullptr, defaultLang);
    return work.write();
}

std::string xnote::notebook::Check::calendar(const std::string_view json, const std::string_view defaultLang)
{
    const Work work(json);
    yyjson_mut_val* root = work.root;
    const std::string title = line(root, "title", "title", Limits::title);

    if (title.empty()) invalid("title", "is required");
    putString(work, root, "title", title);
    if (yyjson_mut_obj_get(root, "date") == nullptr) invalid("date", "is required");
    date(root, "date", "date", false);
    blank(root, "end");
    date(root, "end", "end", true);
    timeOf(root, "time");
    timeOf(root, "endTime");
    const std::string start = read(root, "date");
    const std::string end = read(root, "end");
    if (yyjson_mut_is_null(yyjson_mut_obj_get(root, "end"))) yyjson_mut_obj_remove_str(root, "end");
    if (!end.empty() && end < start) invalid("end", "must not be before date");
    if (!read(root, "endTime").empty()) {
        if (read(root, "time").empty()) invalid("endTime", "needs a start time");
        if ((end.empty() || end == start) && read(root, "endTime") <= read(root, "time")) invalid("endTime", "must be after time");
    }
    const std::string kind = line(root, "kind", "kind", 16);
    if (kind.empty()) putString(work, root, "kind", "meeting");
    else if (kind != "meeting" && kind != "deadline" && kind != "personal" && kind != "travel" && kind != "focus") invalid("kind", "must be meeting, deadline, personal, travel or focus");
    optional(work, "note", 64u << 10, false);
    tags(work, "calendar");
    languages(work, {{"title", Limits::title, true}, {"note", 64u << 10, false}}, nullptr, defaultLang);
    return work.write();
}

std::string xnote::notebook::Check::bookmark(const std::string_view json, const std::string_view defaultLang)
{
    const Work work(json);
    yyjson_mut_val* root = work.root;
    const std::string url = line(root, "url", "url", 2048);

    if (url.empty()) invalid("url", "is required");
    if (url.find(' ') != std::string::npos) invalid("url", "no space");
    const std::string site = hostOf(url);
    if (site.empty()) invalid("url", "must be an http or https address with a host");
    putString(work, root, "url", url);
    putString(work, root, "site", site);
    const std::string title = line(root, "title", "title", Limits::title);
    putString(work, root, "title", title.empty() ? site : title);
    optional(work, "notes", 64u << 10, false);
    tags(work, "bookmark");
    blank(root, "saved");
    date(root, "saved", "saved", true);
    if (read(root, "saved").empty()) putString(work, root, "saved", Check::today());
    put(work, root, "preview", yyjson_mut_null(work.doc())); // filled by the link tools of a later version
    languages(work, {{"title", Limits::title, true}, {"notes", 64u << 10, false}}, nullptr, defaultLang);
    return work.write();
}

std::string xnote::notebook::Check::snippet(const std::string_view json, const std::string_view defaultLang)
{
    const Work work(json);
    yyjson_mut_val* root = work.root;
    const std::string title = line(root, "title", "title", Limits::title);

    if (title.empty()) invalid("title", "is required");
    putString(work, root, "title", title);
    std::string syntax = line(root, "syntax", "syntax", 32);
    std::transform(syntax.begin(), syntax.end(), syntax.begin(), [](const char c) {return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;});
    if (syntax.empty()) syntax = "text";
    if (syntax.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789+#._-") != std::string::npos) invalid("syntax", "must be a name of a-z, 0-9, + # . _ -");
    putString(work, root, "syntax", syntax);
    putString(work, root, "code", text(root, "code", "code", 512u << 10, false));
    optional(work, "desc", 4096, false);
    tags(work, "snippet");
    languages(work, {{"title", Limits::title, true}, {"desc", 4096, false}}, nullptr, defaultLang);
    return work.write();
}

std::string xnote::notebook::Check::templ(const std::string_view json)
{
    const Work work(json);
    yyjson_mut_val* root = work.root;

    localized(work, "name", Limits::title, true, true);
    localized(work, "desc", 1000, false, true);
    localized(work, "body", Limits::body, true, false);
    std::string icon = line(root, "icon", "icon", 32);
    if (icon.empty()) icon = "template";
    if (icon.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != std::string::npos) invalid("icon", "must be a name of a-z, 0-9, -");
    putString(work, root, "icon", icon);
    yyjson_mut_val* kinds = yyjson_mut_obj_get(root, "kinds");
    yyjson_mut_val* clean = yyjson_mut_arr(work.doc());
    bool pages = false;
    bool days = false;

    if (kinds != nullptr && !yyjson_mut_is_null(kinds)) {
        if (!yyjson_mut_is_arr(kinds)) invalid("kinds", "must be a list: pages, journal");
        std::size_t index = 0;
        std::size_t max = 0;
        yyjson_mut_val* item = nullptr;
        yyjson_mut_arr_foreach(kinds, index, max, item) {
            const std::string value = yyjson_mut_is_str(item) ? std::string(yyjson_mut_get_str(item), yyjson_mut_get_len(item)) : std::string();

            if (value == "pages") pages = true;
            else if (value == "journal") days = true;
            else invalid("kinds", "only pages or journal");
        }
    }
    if (!pages && !days) pages = true;
    if (pages) yyjson_mut_arr_add_str(work.doc(), clean, "pages");
    if (days) yyjson_mut_arr_add_str(work.doc(), clean, "journal");
    put(work, root, "kinds", clean);
    return work.write();
}

std::string xnote::notebook::Check::other(const std::string_view json)
{
    const Work work(json);

    return work.write();
}

std::string xnote::notebook::Check::today(void)
{
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    char text[16] = {0};

    #ifdef _WIN32
        localtime_s(&local, &now);
    #else
        localtime_r(&now, &local);
    #endif
    (void)std::strftime(text, sizeof(text), "%Y-%m-%d", &local);
    return text;
}
