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
##  @file ContentSettings.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/content/ContentSettings.hpp"
#include "xnote/notebook/content/Check.hpp"
#include "xnote/notebook/NotebookType.hpp"
#include "xnote/notebook/content/Page.hpp"
#include <string_view>
#include <algorithm>
#include <yyjson.h>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <vector>
#include <set>

namespace {

constexpr std::size_t maxLangs = 16;
constexpr std::size_t maxKnown = 64;

[[noreturn]] void invalid(const std::string& path, const std::string& rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookInvalid, path + ": " + rule);
}

// The values, in the order of the JSON written back
struct Values {
    std::vector<std::string> langs = {"en", "fr"};
    std::string defaultLang = "en";
    std::string fallback = "default";
    bool untranslated = true;
    std::string name = "Anonymous";
    std::string lang; // empty: the default language
};

std::string string_of(yyjson_val* object, const char* key)
{
    yyjson_val* value = object == nullptr ? nullptr : yyjson_obj_get(object, key);

    return value != nullptr && yyjson_is_str(value) ? std::string(yyjson_get_str(value), yyjson_get_len(value)) : std::string();
}

// Reads what is stored (already clean: trusted, but a damaged text gives the defaults)
Values load(const std::string_view stored)
{
    Values out;
    yyjson_doc* doc = stored.empty() ? nullptr : yyjson_read(stored.data(), stored.size(), YYJSON_READ_NOFLAG);
    yyjson_val* root = doc == nullptr ? nullptr : yyjson_doc_get_root(doc);
    yyjson_val* content = root == nullptr ? nullptr : yyjson_obj_get(root, "content");
    yyjson_val* author = root == nullptr ? nullptr : yyjson_obj_get(root, "author");
    yyjson_val* langs = content == nullptr ? nullptr : yyjson_obj_get(content, "langs");

    if (langs != nullptr && yyjson_is_arr(langs) && yyjson_arr_size(langs) > 0) {
        std::size_t index = 0;
        std::size_t max = 0;
        yyjson_val* item = nullptr;

        out.langs.clear();
        yyjson_arr_foreach(langs, index, max, item) if (yyjson_is_str(item)) out.langs.emplace_back(yyjson_get_str(item), yyjson_get_len(item));
    }
    if (!string_of(content, "defaultLang").empty()) out.defaultLang = string_of(content, "defaultLang");
    if (!string_of(content, "fallback").empty()) out.fallback = string_of(content, "fallback");
    yyjson_val* tags = content == nullptr ? nullptr : yyjson_obj_get(content, "untranslatedTags");
    if (tags != nullptr && yyjson_is_bool(tags)) out.untranslated = yyjson_is_true(tags);
    if (!string_of(author, "name").empty()) out.name = string_of(author, "name");
    if (!string_of(author, "lang").empty()) out.lang = string_of(author, "lang");
    yyjson_doc_free(doc);
    return out;
}

std::string dump(const Values& values, const std::string_view known)
{
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    yyjson_mut_val* root = yyjson_mut_obj(doc);
    yyjson_mut_val* content = yyjson_mut_obj(doc);
    yyjson_mut_val* langs = yyjson_mut_arr(doc);
    yyjson_mut_val* author = yyjson_mut_obj(doc);
    std::size_t length = 0;

    yyjson_mut_doc_set_root(doc, root);
    for (const std::string& lang: values.langs) yyjson_mut_arr_add_strncpy(doc, langs, lang.data(), lang.size());
    yyjson_mut_obj_add_val(doc, content, "langs", langs);
    yyjson_mut_obj_add_strncpy(doc, content, "defaultLang", values.defaultLang.data(), values.defaultLang.size());
    yyjson_mut_obj_add_strncpy(doc, content, "fallback", values.fallback.data(), values.fallback.size());
    yyjson_mut_obj_add_bool(doc, content, "untranslatedTags", values.untranslated);
    yyjson_mut_obj_add_strncpy(doc, author, "name", values.name.data(), values.name.size());
    const std::string lang = values.lang.empty() ? values.defaultLang : values.lang;
    yyjson_mut_obj_add_strncpy(doc, author, "lang", lang.data(), lang.size());
    yyjson_mut_obj_add_val(doc, root, "content", content);
    yyjson_mut_obj_add_val(doc, root, "author", author);
    if (!known.empty()) {
        yyjson_doc* list = yyjson_read(known.data(), known.size(), YYJSON_READ_NOFLAG);

        if (list != nullptr) yyjson_mut_obj_add_val(doc, root, "known", yyjson_val_mut_copy(doc, yyjson_doc_get_root(list)));
        yyjson_doc_free(list);
    }
    char* text = yyjson_mut_write(doc, YYJSON_WRITE_NOFLAG, &length);
    std::string out(text == nullptr ? "{}" : std::string(text, length));

    std::free(text);
    yyjson_mut_doc_free(doc);
    return out;
}

// ---------- Patch ---------- //
// The new list of languages, without duplicate
std::vector<std::string> patchedLangs(yyjson_val* langs)
{
    std::vector<std::string> list;
    std::size_t index = 0;
    std::size_t max = 0;
    yyjson_val* item = nullptr;

    if (!yyjson_is_arr(langs)) invalid("content.langs", "must be a list of language codes");
    yyjson_arr_foreach(langs, index, max, item) {
        const std::string lang = yyjson_is_str(item) ? std::string(yyjson_get_str(item), yyjson_get_len(item)) : std::string();

        if (!xnote::notebook::Check::isLang(lang)) invalid("content.langs", "every item must be a language code");
        if (std::find(list.begin(), list.end(), lang) == list.end()) list.push_back(lang);
    }
    if (list.empty() || list.size() > maxLangs) invalid("content.langs", "from 1 to 16 languages");
    return list;
}

// The `content` member of a patch over the values
void mergeContent(yyjson_val* content, Values& values)
{
    if (!yyjson_is_obj(content)) invalid("content", "must be an object");
    yyjson_val* langs = yyjson_obj_get(content, "langs");

    if (langs != nullptr) values.langs = patchedLangs(langs);
    if (yyjson_obj_get(content, "defaultLang") != nullptr) values.defaultLang = string_of(content, "defaultLang");
    if (yyjson_obj_get(content, "fallback") != nullptr) {
        values.fallback = string_of(content, "fallback");
        if (values.fallback != "default" && values.fallback != "any" && values.fallback != "hide") invalid("content.fallback", "must be default, any or hide");
    }
    yyjson_val* tags = yyjson_obj_get(content, "untranslatedTags");

    if (tags != nullptr) {
        if (!yyjson_is_bool(tags)) invalid("content.untranslatedTags", "must be true or false");
        values.untranslated = yyjson_is_true(tags);
    }
}

// The `author` member of a patch over the values
void mergeAuthor(yyjson_val* author, Values& values)
{
    if (!yyjson_is_obj(author)) invalid("author", "must be an object");
    if (yyjson_obj_get(author, "name") != nullptr) {
        if (!yyjson_is_str(yyjson_obj_get(author, "name"))) invalid("author.name", "must be a text");
        values.name = xnote::notebook::Check::name(string_of(author, "name"));
        if (values.name.empty()) values.name = "Anonymous";
    }
    if (yyjson_obj_get(author, "lang") != nullptr) values.lang = string_of(author, "lang");
}

} // namespace

std::string xnote::notebook::ContentSettings::view(const std::string_view stored, const std::string_view known) // xstyle: ignore CPP-SINGLE-STATEMENT (uses a file-local helper)
{
    return dump(load(stored), known.empty() ? std::string_view("[]") : known);
}

std::string xnote::notebook::ContentSettings::authorLang(const std::string_view stored)
{
    const Values values = load(stored);

    return values.lang.empty() ? values.defaultLang : values.lang;
}

std::string xnote::notebook::ContentSettings::merge(const std::string_view stored, const std::string_view patch)
{
    Values values = load(stored);
    yyjson_doc* doc = yyjson_read(patch.data(), patch.size(), YYJSON_READ_NOFLAG);
    yyjson_val* root = doc == nullptr ? nullptr : yyjson_doc_get_root(doc);

    if (root == nullptr || !yyjson_is_obj(root)) {
        yyjson_doc_free(doc);
        invalid("data", "must be a JSON object");
    }
    try {
        yyjson_val* content = yyjson_obj_get(root, "content");
        yyjson_val* author = yyjson_obj_get(root, "author");

        if (content != nullptr) mergeContent(content, values);
        if (author != nullptr) mergeAuthor(author, values);
    } catch (...) {
        yyjson_doc_free(doc);
        throw;
    }
    yyjson_doc_free(doc);
    if (!Check::isLang(values.defaultLang) || std::find(values.langs.begin(), values.langs.end(), values.defaultLang) == values.langs.end()) invalid("content.defaultLang", "must be one of the languages");
    std::erase(values.langs, values.defaultLang);
    values.langs.insert(values.langs.begin(), values.defaultLang);
    if (values.lang.empty()) values.lang = values.defaultLang;
    if (std::find(values.langs.begin(), values.langs.end(), values.lang) == values.langs.end()) invalid("author.lang", "must be one of the languages");
    return dump(values, {});
}

std::string xnote::notebook::ContentSettings::knownNames(const xnote::notebook::IRecords& records, const std::string_view stored)
{
    std::set<std::string> names;
    xnote::storage::Query query;

    names.insert(load(stored).name);
    query.kind = "pages";
    query.limit = 500;
    do {
        const xnote::storage::Page page = records.list(query);

        for (const xnote::storage::Record& record: page.records)
            for (const std::string& name: Page::list(record.data, "authors")) names.insert(name);
        query.cursor = page.next;
    } while (!query.cursor.empty() && names.size() < maxKnown);
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    yyjson_mut_val* list = yyjson_mut_arr(doc);
    std::size_t length = 0;
    std::size_t count = 0;

    yyjson_mut_doc_set_root(doc, list);
    for (const std::string& name: names) {
        if (++count > maxKnown) break;
        yyjson_mut_arr_add_strncpy(doc, list, name.data(), name.size());
    }
    char* text = yyjson_mut_write(doc, YYJSON_WRITE_NOFLAG, &length);
    std::string out(text == nullptr ? "[]" : std::string(text, length));

    std::free(text);
    yyjson_mut_doc_free(doc);
    return out;
}
