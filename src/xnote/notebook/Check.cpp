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
#include <unordered_set>
#include <string_view>
#include <algorithm>
#include <yyjson.h>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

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

void languages(const Work& work)
{
    yyjson_mut_val* root = work.root;
    std::string source = "en";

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
    yyjson_mut_val* key = nullptr;
    yyjson_mut_val* entry = nullptr;
    std::size_t kept = 0;

    yyjson_mut_obj_foreach(tr, index, max, key, entry) {
        const std::string lang(yyjson_mut_get_str(key), yyjson_mut_get_len(key));
        const std::string path = "tr." + lang;

        if (!xnote::notebook::Check::isLang(lang)) invalid("tr", "the key '" + cut(lang, 16) + "' is not a language code");
        if (!yyjson_mut_is_obj(entry)) invalid(path, "must be an object {title, body}");
        std::string body = text(entry, "body", path + ".body", Limits::body, false);
        const std::string title = line(entry, "title", path + ".title", Limits::title);
        if (lang == source || trimmed(body).empty()) continue; // no translation: the page falls back to its source
        if (++kept + 1 > Limits::languages) limit("tr", "over " + std::to_string(Limits::languages - 1) + " translations");
        yyjson_mut_val* item = yyjson_mut_obj(work.doc());
        if (!title.empty()) putString(work, item, "title", title);
        putString(work, item, "body", body);
        yyjson_mut_obj_add(clean, yyjson_mut_strncpy(work.doc(), lang.data(), lang.size()), item); // the key is copied: `lang` is a local
    }
    if (kept == 0) yyjson_mut_obj_remove_str(root, "tr");
    else put(work, root, "tr", clean);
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
    const int month = (text[5] - '0') * 10 + (text[6] - '0');
    const int day = (text[8] - '0') * 10 + (text[9] - '0');
    return month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

bool xnote::notebook::Check::isLang(const std::string_view text)
{
    return (text.size() == 2 || text.size() == 3) && std::all_of(text.begin(), text.end(), [](const char c) {return c >= 'a' && c <= 'z';});
}

// ---------- Kinds ---------- //
std::string xnote::notebook::Check::normalize(const std::string_view kind, const std::string_view json, const xnote::storage::Author& author)
{
    if (kind == "pages") return Check::page(json, author);
    if (kind == "journal") return Check::journal(json);
    if (kind == "tasks") return Check::task(json);
    if (kind == "calendar") return Check::calendar(json);
    if (kind == "media" || kind == "bookmarks" || kind == "snippets" || kind == "tables" || kind == "templates") return Check::other(json);
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookUnknownKind, std::string(kind.substr(0, 32)));
}

std::string xnote::notebook::Check::page(const std::string_view json, const xnote::storage::Author& author)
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
    languages(work);
    return work.write();
}

std::string xnote::notebook::Check::journal(const std::string_view json)
{
    const Work work(json);
    yyjson_mut_val* root = work.root;
    yyjson_mut_val* day = yyjson_mut_obj_get(root, "date");

    if (day == nullptr) invalid("date", "is required");
    date(root, "date", "date", false);
    bodies(work, Limits::journalBody);
    integer(root, "mood", "mood", 0, 5);
    tags(work, "journal");
    return work.write();
}

std::string xnote::notebook::Check::task(const std::string_view json)
{
    const Work work(json);
    yyjson_mut_val* root = work.root;
    const std::string title = line(root, "title", "title", 500);

    if (title.empty()) invalid("title", "is required");
    putString(work, root, "title", title);
    boolean(root, "done", "done");
    integer(root, "priority", "priority", 1, 3);
    date(root, "due", "due", true);
    (void)line(root, "page", "page", Limits::title);
    tags(work, "task");
    return work.write();
}

std::string xnote::notebook::Check::calendar(const std::string_view json)
{
    const Work work(json);
    yyjson_mut_val* root = work.root;
    const std::string title = line(root, "title", "title", Limits::title);

    if (title.empty()) invalid("title", "is required");
    putString(work, root, "title", title);
    if (yyjson_mut_obj_get(root, "date") == nullptr) invalid("date", "is required");
    date(root, "date", "date", false);
    date(root, "end", "end", true);
    (void)line(root, "time", "time", 16);
    tags(work, "calendar");
    return work.write();
}

std::string xnote::notebook::Check::other(const std::string_view json)
{
    const Work work(json);

    return work.write();
}
