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
##  @file Label.cpp
File Description:
##  Labels of the nodes read from the JSON document of a record
\**************************************************************/
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/graph/Label.hpp"
#include <string_view>
#include <yyjson.h>
#include <cstdlib>
#include <cstdio>
#include <string>

/* ------------------------------- helpers ------------------------------- */

namespace {

// The root object of a document, nullptr when it is not an object (the document is freed by the caller)
yyjson_val* root_of(yyjson_doc* doc)
{
    yyjson_val* root = doc != nullptr ? yyjson_doc_get_root(doc) : nullptr;

    return root != nullptr && yyjson_is_obj(root) ? root : nullptr;
}

std::string string_of(yyjson_val* value)
{
    return yyjson_is_str(value) ? std::string(yyjson_get_str(value), yyjson_get_len(value)) : std::string();
}

}

/* ------------------------------- Label ------------------------------- */

std::string xnote::graph::Label::quote(const std::string_view text)
{
    std::string out = "\"";
    char buffer[8];

    for (const char c: text) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
            out += buffer;
        } else out += c;
    }
    return out + "\"";
}

std::string xnote::graph::Label::text(const std::string& data, const std::string_view key)
{
    yyjson_doc* doc = yyjson_read(data.data(), data.size(), YYJSON_READ_NOFLAG);
    yyjson_val* root = root_of(doc);
    std::string out;

    if (root != nullptr) out = string_of(yyjson_obj_getn(root, key.data(), key.size()));
    yyjson_doc_free(doc);
    return out;
}

std::string xnote::graph::Label::of(const std::string& data, const std::string& fallback)
{
    yyjson_doc* doc = yyjson_read(data.data(), data.size(), YYJSON_READ_NOFLAG);
    yyjson_val* root = root_of(doc);
    yyjson_val* title = root != nullptr ? yyjson_obj_get(root, "title") : nullptr;
    std::string out;

    if (root != nullptr && title == nullptr) title = yyjson_obj_get(root, "name");
    if (title != nullptr && yyjson_is_str(title) && yyjson_get_len(title) > 0) {
        yyjson_val* lang = yyjson_obj_get(root, "lang");
        yyjson_val* tr = yyjson_obj_get(root, "tr");
        std::string main = string_of(title);
        std::string translated;
        std::size_t index = 0;
        std::size_t max = 0;
        yyjson_val* key = nullptr;
        yyjson_val* entry = nullptr;

        if (tr != nullptr && yyjson_is_obj(tr)) {
            yyjson_obj_foreach(tr, index, max, key, entry) {
                const std::string text = yyjson_is_obj(entry) ? string_of(yyjson_obj_get(entry, "title")) : std::string();

                if (!text.empty()) translated += "," + xnote::graph::Label::quote(string_of(key)) + ":" + xnote::graph::Label::quote(text);
            }
        }
        if (translated.empty()) out = xnote::graph::Label::quote(main);
        else out = "{" + xnote::graph::Label::quote(yyjson_is_str(lang) ? string_of(lang) : std::string("en")) + ":" + xnote::graph::Label::quote(main) + translated + "}";
    } else if (title != nullptr && yyjson_is_obj(title) && yyjson_obj_size(title) > 0) {
        size_t length = 0;
        char* json = yyjson_val_write(title, YYJSON_WRITE_NOFLAG, &length);

        if (json != nullptr) out.assign(json, length);
        std::free(json);
    }
    yyjson_doc_free(doc);
    return out.empty() ? xnote::graph::Label::quote(fallback) : out;
}
