/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 07/12/2026 by @author Tsukini

File Name:
##  @file Extract.cpp

File Description:
##  The fields of each kind of the allow list, one Doc per content language
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/search/Extract.hpp"
#include <string_view>
#include <functional>
#include <algorithm>
#include <yyjson.h>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

/* ------------------------------- helpers ------------------------------- */

namespace {

enum Field: std::size_t {Title = 0, Alias = 1, Tags = 2, Heading = 3, Meta = 4, Body = 5};

// A parsed document, freed at the end of the scope
class Document {
    private:
        yyjson_doc* _doc = nullptr;

    public:
        yyjson_val* root(void) const {return this->_doc == nullptr ? nullptr : yyjson_doc_get_root(this->_doc);};

        Document& operator=(const Document& other) = delete;
        Document(const Document& other) = delete;

        Document(const std::string_view text)
        {
            if (!text.empty()) this->_doc = yyjson_read(text.data(), text.size(), 0);
        };

        ~Document() {if (this->_doc != nullptr) yyjson_doc_free(this->_doc);};
};

yyjson_val* member(yyjson_val* object, const char* key)
{
    return yyjson_is_obj(object) ? yyjson_obj_get(object, key) : nullptr;
}

std::string string_of(yyjson_val* value)
{
    return yyjson_is_str(value) ? std::string(yyjson_get_str(value), yyjson_get_len(value)) : std::string();
}

// The text of a value in `lang`: a string as it is, a language object in `lang` (else en, else its first text), a list joined
std::string text_of(yyjson_val* value, const std::string& lang)
{
    if (value == nullptr) return {};
    if (yyjson_is_str(value)) return string_of(value);
    if (yyjson_is_int(value)) return std::to_string(yyjson_get_sint(value));
    if (yyjson_is_real(value)) {
        char buffer[32] = {0};

        std::snprintf(buffer, sizeof(buffer), "%g", yyjson_get_real(value));
        return buffer;
    }
    if (yyjson_is_arr(value)) {
        std::string out;
        std::size_t index = 0;
        std::size_t max = 0;
        yyjson_val* item = nullptr;

        yyjson_arr_foreach(value, index, max, item) {
            const std::string text = text_of(item, lang);

            if (text.empty()) continue;
            if (!out.empty()) out += ", ";
            out += text;
        }
        return out;
    }
    if (yyjson_is_obj(value)) {
        std::size_t index = 0;
        std::size_t max = 0;
        yyjson_val* key = nullptr;
        yyjson_val* item = nullptr;

        if (!lang.empty() && yyjson_is_str(yyjson_obj_get(value, lang.c_str()))) return string_of(yyjson_obj_get(value, lang.c_str()));
        if (yyjson_is_str(yyjson_obj_get(value, "en"))) return string_of(yyjson_obj_get(value, "en"));
        yyjson_obj_foreach(value, index, max, key, item)
            if (yyjson_is_str(item)) return string_of(item);
    }
    return {};
}

// The languages of the language objects among these values, in order of first use (16 at most)
void languages_of(yyjson_val* value, std::vector<std::string>& out)
{
    std::size_t index = 0;
    std::size_t max = 0;
    yyjson_val* key = nullptr;
    yyjson_val* item = nullptr;

    if (!yyjson_is_obj(value)) return;
    yyjson_obj_foreach(value, index, max, key, item) {
        const std::string name = string_of(key);

        if (out.size() < 16 && yyjson_is_str(item) && std::find(out.begin(), out.end(), name) == out.end()) out.push_back(name);
    }
}

// Markdown headings of a text (`#` lines), joined
std::string headings(const std::string& text)
{
    std::string out;
    std::size_t from = 0;

    while (from < text.size()) {
        std::size_t end = text.find('\n', from);
        std::string_view line = std::string_view(text).substr(from, end == std::string::npos ? std::string::npos : end - from);
        std::size_t at = 0;

        while (at < line.size() && at < 3 && line[at] == ' ')
            ++at;
        if (at < line.size() && line[at] == '#') {
            while (at < line.size() && line[at] == '#')
                ++at;
            while (at < line.size() && (line[at] == ' ' || line[at] == '\t'))
                ++at;
            if (at < line.size()) {
                if (!out.empty()) out += " · ";
                out += line.substr(at);
            }
        }
        if (end == std::string::npos) break;
        from = end + 1;
    }
    return out;
}

void add(std::string& field, const std::string& text, const char* separator = ", ")
{
    if (text.empty()) return;
    if (!field.empty()) field += separator;
    field += text;
}

// The member of a `lang` + `tr` kind in one language: the translation when it has this member, else the source
yyjson_val* translated(yyjson_val* root, const std::string& lang, const std::string& source, const char* key)
{
    yyjson_val* tr = member(member(root, "tr"), lang.c_str());

    if (lang != source && yyjson_is_str(member(tr, key))) return member(tr, key);
    return member(root, key);
}

// Fields of a kind with `lang` + `tr`, in one language
xnote::search::Doc translated_doc(const std::string_view kind, const std::string_view id, yyjson_val* root, const std::string& lang, const std::string& source)
{
    xnote::search::Doc doc;
    const std::function<std::string(const char*)> get = [&](const char* key) {return text_of(translated(root, lang, source, key), lang);};

    doc.lang = lang;
    doc.fields[Tags] = text_of(member(root, "tags"), lang);
    if (kind == "pages") {
        doc.fields[Title] = get("title");
        doc.fields[Body] = get("body");
        doc.fields[Heading] = headings(doc.fields[Body]);
    } else if (kind == "journal") {
        doc.fields[Title] = std::string(id);
        doc.fields[Body] = get("body");
        doc.fields[Heading] = headings(doc.fields[Body]);
    } else if (kind == "tasks") {
        doc.fields[Title] = get("title");
        doc.fields[Meta] = get("page");
        doc.fields[Body] = get("note");
    } else if (kind == "calendar") {
        doc.fields[Title] = get("title");
        doc.fields[Body] = get("note");
    } else if (kind == "bookmarks") {
        doc.fields[Title] = get("title");
        doc.fields[Alias] = get("site");
        doc.fields[Meta] = get("url");
        doc.fields[Body] = get("notes");
    } else if (kind == "snippets") {
        doc.fields[Title] = get("title");
        add(doc.fields[Tags], string_of(member(root, "syntax")));
        doc.fields[Meta] = get("desc");
        doc.fields[Body] = get("code");
    }
    return doc;
}

bool is_translated_kind(const std::string_view kind)
{
    return kind == "pages" || kind == "journal" || kind == "tasks" || kind == "calendar" || kind == "bookmarks" || kind == "snippets";
}

// Cells of a row by the columns of its table: (column index, type, value)
template<typename Fn>
void each_cell(yyjson_val* row, yyjson_val* table, Fn fn)
{
    yyjson_val* columns = member(table, "columns");
    yyjson_val* cells = member(row, "cells");
    std::size_t index = 0;
    std::size_t max = 0;
    yyjson_val* column = nullptr;

    if (!yyjson_is_arr(columns) || !yyjson_is_obj(cells)) return;
    yyjson_arr_foreach(columns, index, max, column) {
        const std::string id = string_of(member(column, "id"));
        yyjson_val* value = id.empty() ? nullptr : yyjson_obj_get(cells, id.c_str());

        if (value != nullptr) fn(index, string_of(member(column, "type")), value);
    }
}

std::vector<std::string> row_tags(yyjson_val* row, yyjson_val* table)
{
    std::vector<std::string> out;

    each_cell(row, table, [&](const std::size_t, const std::string& type, yyjson_val* value) {
        if (type != "select" && type != "multiselect" && type != "person") return;
        if (yyjson_is_str(value)) out.push_back(string_of(value));
        else if (yyjson_is_arr(value)) {
            std::size_t index = 0;
            std::size_t max = 0;
            yyjson_val* item = nullptr;

            yyjson_arr_foreach(value, index, max, item)
                if (yyjson_is_str(item)) out.push_back(string_of(item));
        }
    });
    return out;
}

// Fields of a kind with language objects, in one language
xnote::search::Doc object_doc(const std::string_view kind, yyjson_val* root, yyjson_val* parent, const std::string& lang)
{
    xnote::search::Doc doc;

    doc.lang = lang;
    if (kind == "templates") {
        doc.fields[Title] = text_of(member(root, "name"), lang);
        doc.fields[Meta] = text_of(member(root, "desc"), lang);
        doc.fields[Body] = text_of(member(root, "body"), lang);
        doc.fields[Heading] = headings(doc.fields[Body]);
    } else if (kind == "media") {
        doc.fields[Title] = text_of(member(root, "title"), lang);
        doc.fields[Tags] = text_of(member(root, "tags"), lang);
        doc.fields[Meta] = text_of(member(root, "caption"), lang);
    } else if (kind == "tables") {
        yyjson_val* columns = member(root, "columns");
        std::size_t index = 0;
        std::size_t max = 0;
        yyjson_val* column = nullptr;

        doc.fields[Title] = text_of(member(root, "name"), lang);
        doc.fields[Meta] = text_of(member(root, "desc"), lang);
        if (yyjson_is_arr(columns)) {
            yyjson_arr_foreach(columns, index, max, column)
                add(doc.fields[Heading], text_of(member(column, "name"), lang));
        }
    } else if (kind == "rows") {
        for (const std::string& tag: row_tags(root, parent))
            add(doc.fields[Tags], tag);
        each_cell(root, parent, [&](const std::size_t index, const std::string& type, yyjson_val* value) {
            if (index == 0) doc.fields[Title] = text_of(value, lang);
            else if (type == "text") add(doc.fields[Body], text_of(value, lang), "\n");
            else if (type == "url" || type == "date" || type == "number" || type == "rating") add(doc.fields[Meta], text_of(value, lang));
        });
    }
    return doc;
}

// The languages of a kind with language objects
std::vector<std::string> object_languages(const std::string_view kind, yyjson_val* root, yyjson_val* parent)
{
    std::vector<std::string> out;

    if (kind == "templates") {
        for (const char* key: {"name", "desc", "body"})
            languages_of(member(root, key), out);
    } else if (kind == "media") {
        for (const char* key: {"title", "caption"})
            languages_of(member(root, key), out);
    } else if (kind == "tables") {
        yyjson_val* columns = member(root, "columns");
        std::size_t index = 0;
        std::size_t max = 0;
        yyjson_val* column = nullptr;

        for (const char* key: {"name", "desc"})
            languages_of(member(root, key), out);
        if (yyjson_is_arr(columns)) {
            yyjson_arr_foreach(columns, index, max, column)
                languages_of(member(column, "name"), out);
        }
    } else if (kind == "rows") {
        each_cell(root, parent, [&](const std::size_t, const std::string& type, yyjson_val* value) {
            if (type == "text") languages_of(value, out);
        });
    }
    if (out.empty()) out.push_back("");
    return out;
}

bool is_empty(const xnote::search::Doc& doc)
{
    return std::all_of(doc.fields.begin(), doc.fields.end(), [](const std::string& field) {return field.empty();});
}

}

/* ------------------------------- Extract ------------------------------- */

bool xnote::search::Extract::indexed(const std::string_view kind) // xstyle: ignore CPP-SINGLE-STATEMENT (uses a file-local helper)
{
    return is_translated_kind(kind) || kind == "templates" || kind == "media" || kind == "tables" || kind == "rows";
}

std::vector<std::string> xnote::search::Extract::kinds(void)
{
    return {"pages", "journal", "tasks", "calendar", "templates", "bookmarks", "snippets", "media", "tables", "rows"};
}

std::string xnote::search::Extract::fieldName(const std::size_t field)
{
    static const char* names[XNOTE_SEARCH_FIELDS] = {"title", "alias", "tags", "heading", "meta", "body"};

    return field < XNOTE_SEARCH_FIELDS ? names[field] : "";
}

std::vector<xnote::search::Doc> xnote::search::Extract::rows(const std::string_view kind, const std::string_view id, const std::string_view data, const std::string_view parent)
{
    std::vector<xnote::search::Doc> out;
    const Document document(data);
    yyjson_val* root = document.root();

    if (!xnote::search::Extract::indexed(kind) || !yyjson_is_obj(root)) return out;
    if (is_translated_kind(kind)) {
        const std::string source = string_of(member(root, "lang"));
        yyjson_val* tr = member(root, "tr");
        std::size_t index = 0;
        std::size_t max = 0;
        yyjson_val* key = nullptr;
        yyjson_val* item = nullptr;

        out.push_back(translated_doc(kind, id, root, source, source));
        if (yyjson_is_obj(tr)) {
            yyjson_obj_foreach(tr, index, max, key, item) {
                const std::string lang = string_of(key);

                if (lang.empty() || lang == source || !yyjson_is_obj(item) || out.size() >= 16) continue;
                out.push_back(translated_doc(kind, id, root, lang, source));
            }
        }
    } else {
        const Document table(kind == "rows" ? parent : std::string_view());

        if (kind == "rows" && !yyjson_is_obj(table.root())) return out; // a row without its table: its columns are unknown
        for (const std::string& lang: object_languages(kind, root, table.root()))
            out.push_back(object_doc(kind, root, table.root(), lang));
    }
    for (std::size_t slot = 0; slot < out.size(); ++slot)
        out[slot].slot = static_cast<int>(slot);
    if (out.size() == 1 && is_empty(out[0])) out.clear();
    return out;
}

std::vector<std::string> xnote::search::Extract::tags(const std::string_view kind, const std::string_view data, const std::string_view parent)
{
    std::vector<std::string> out;
    const Document document(data);
    yyjson_val* root = document.root();

    if (!xnote::search::Extract::indexed(kind) || !yyjson_is_obj(root)) return out;
    if (kind == "rows") {
        const Document table(parent);

        return row_tags(root, table.root());
    }
    if (yyjson_is_arr(member(root, "tags"))) {
        std::size_t index = 0;
        std::size_t max = 0;
        yyjson_val* item = nullptr;

        yyjson_arr_foreach(member(root, "tags"), index, max, item)
            if (yyjson_is_str(item)) out.push_back(string_of(item));
    }
    if (kind == "snippets" && yyjson_is_str(member(root, "syntax"))) out.push_back(string_of(member(root, "syntax")));
    return out;
}
