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
##  @file Page.cpp

File Description:
##  Reads of the JSON of a page or a journal entry: titles, texts by language, links
\**************************************************************/

#include "xnote/notebook/content/Links.hpp"
#include "xnote/notebook/content/Page.hpp"
#include <string_view>
#include <functional>
#include <algorithm>
#include <yyjson.h>
#include <string>
#include <vector>

namespace {

class Doc {
    private:
        yyjson_doc* _doc = nullptr;

    public:
        yyjson_val* root = nullptr;

        Doc& operator=(const Doc& other) = delete;
        Doc(const Doc& other) = delete;

        explicit Doc(const std::string_view json)
        {
            this->_doc = yyjson_read(json.data(), json.size(), YYJSON_READ_NOFLAG);
            if (this->_doc != nullptr && yyjson_is_obj(yyjson_doc_get_root(this->_doc))) this->root = yyjson_doc_get_root(this->_doc);
        }

        ~Doc() {yyjson_doc_free(this->_doc);};
};

std::string member(yyjson_val* object, const char* key)
{
    yyjson_val* value = object == nullptr ? nullptr : yyjson_obj_get(object, key);

    if (value == nullptr || !yyjson_is_str(value)) return {};
    return std::string(yyjson_get_str(value), yyjson_get_len(value));
}

// Every translated entry {title, body} of the page
template <typename Function>
void each(yyjson_val* root, Function function)
{
    yyjson_val* tr = root == nullptr ? nullptr : yyjson_obj_get(root, "tr");
    std::size_t index = 0;
    std::size_t max = 0;
    yyjson_val* key = nullptr;
    yyjson_val* entry = nullptr;

    if (tr == nullptr || !yyjson_is_obj(tr)) return;
    yyjson_obj_foreach(tr, index, max, key, entry) function(entry);
}

} // namespace

std::string xnote::notebook::Page::string(const std::string_view json, const std::string_view key)
{
    const Doc doc(json);

    return member(doc.root, std::string(key).c_str());
}

std::string xnote::notebook::Page::lang(const std::string_view json)
{
    const Doc doc(json);
    const std::string value = member(doc.root, "lang");

    return value.empty() ? std::string("en") : value;
}

std::vector<std::string> xnote::notebook::Page::titles(const std::string_view json)
{
    const Doc doc(json);
    std::vector<std::string> out;
    const std::function<void(const std::string&)> add = [&out](const std::string& title) {
        if (!title.empty() && std::find(out.begin(), out.end(), title) == out.end()) out.push_back(title);
    };

    add(member(doc.root, "title"));
    each(doc.root, [&add](yyjson_val* entry) {add(member(entry, "title"));});
    return out;
}

std::vector<std::string> xnote::notebook::Page::bodies(const std::string_view json, const std::string_view key)
{
    const Doc doc(json);
    const std::string name(key);
    std::vector<std::string> out;

    out.push_back(member(doc.root, name.c_str()));
    each(doc.root, [&out, &name](yyjson_val* entry) {out.push_back(member(entry, name.c_str()));});
    return out;
}

std::vector<xnote::notebook::Link> xnote::notebook::Page::links(const std::string_view json, const std::string_view key)
{
    std::vector<xnote::notebook::Link> out;

    for (const std::string& body: Page::bodies(json, key)) {
        if (out.size() >= Limits::links) break;
        for (xnote::notebook::Link& link: Links::parse(body, Limits::links - out.size())) out.push_back(std::move(link));
    }
    return out;
}

std::int64_t xnote::notebook::Page::integer(const std::string_view json, const std::string_view key, const std::int64_t fallback)
{
    const Doc doc(json);
    yyjson_val* value = doc.root == nullptr ? nullptr : yyjson_obj_getn(doc.root, key.data(), key.size());

    return value != nullptr && yyjson_is_int(value) ? yyjson_get_sint(value) : fallback;
}

bool xnote::notebook::Page::boolean(const std::string_view json, const std::string_view key)
{
    const Doc doc(json);
    yyjson_val* value = doc.root == nullptr ? nullptr : yyjson_obj_getn(doc.root, key.data(), key.size());

    return value != nullptr && yyjson_is_true(value);
}

std::vector<std::string> xnote::notebook::Page::list(const std::string_view json, const std::string_view key)
{
    const Doc doc(json);
    yyjson_val* value = doc.root == nullptr ? nullptr : yyjson_obj_getn(doc.root, key.data(), key.size());
    std::vector<std::string> out;
    std::size_t index = 0;
    std::size_t max = 0;
    yyjson_val* item = nullptr;

    if (value == nullptr || !yyjson_is_arr(value)) return out;
    yyjson_arr_foreach(value, index, max, item)
        if (yyjson_is_str(item)) out.emplace_back(yyjson_get_str(item), yyjson_get_len(item));
    return out;
}

std::string xnote::notebook::Page::localized(const std::string_view json, const std::string_view key, const std::string_view lang)
{
    const Doc doc(json);
    yyjson_val* value = doc.root == nullptr ? nullptr : yyjson_obj_getn(doc.root, key.data(), key.size());

    if (value == nullptr) return {};
    if (yyjson_is_str(value)) return std::string(yyjson_get_str(value), yyjson_get_len(value));
    if (!yyjson_is_obj(value)) return {};
    for (const std::string_view wanted: {lang, std::string_view("en")}) {
        yyjson_val* found = yyjson_obj_getn(value, wanted.data(), wanted.size());

        if (found != nullptr && yyjson_is_str(found)) return std::string(yyjson_get_str(found), yyjson_get_len(found));
    }
    std::size_t index = 0;
    std::size_t max = 0;
    yyjson_val* name = nullptr;
    yyjson_val* entry = nullptr;

    yyjson_obj_foreach(value, index, max, name, entry)
        if (yyjson_is_str(entry)) return std::string(yyjson_get_str(entry), yyjson_get_len(entry));
    return {};
}

std::string xnote::notebook::Page::text(const std::string_view json, const std::string_view lang, const bool title)
{
    const Doc doc(json);
    const char* key = title ? "title" : "body";
    yyjson_val* tr = doc.root == nullptr ? nullptr : yyjson_obj_get(doc.root, "tr");
    yyjson_val* entry = tr == nullptr || !yyjson_is_obj(tr) ? nullptr : yyjson_obj_getn(tr, lang.data(), lang.size());
    const std::string value = member(entry, key);

    return value.empty() ? member(doc.root, key) : value;
}
