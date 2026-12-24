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
##  @file Json.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/server/wire/Json.hpp"
#include <string_view>
#include <algorithm>
#include <optional>
#include <yyjson.h>
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <memory>
#include <vector>

#define XNOTE_MAX_VALUES 1000000 // values of one document

/* ------------------------------- helpers ------------------------------- */

namespace {

struct DocFree {void operator()(yyjson_doc* doc) const {yyjson_doc_free(doc);};};
struct MutFree {void operator()(yyjson_mut_doc* doc) const {yyjson_mut_doc_free(doc);};};
struct TextFree {void operator()(char* text) const {std::free(text);};};

using DocPtr = std::unique_ptr<yyjson_doc, DocFree>;
using MutPtr = std::unique_ptr<yyjson_mut_doc, MutFree>;
using TextPtr = std::unique_ptr<char, TextFree>;

// Nesting of [ and { outside the strings: yyjson reads without recursion, the limit protects the writers and the users
std::size_t depth_of(const std::string_view text)
{
    std::size_t depth = 0;
    std::size_t max = 0;
    bool inString = false;

    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];

        if (inString) {
            if (c == '\\') ++i; // escaped character
            else if (c == '"') inString = false;
            continue;
        }
        if (c == '"') inString = true;
        else if (c == '[' || c == '{') max = std::max(max, ++depth);
        else if ((c == ']' || c == '}') && depth > 0) --depth;
    }
    return max;
}

DocPtr read_doc(const std::string_view text)
{
    yyjson_read_err err;

    return DocPtr(yyjson_read_opts(const_cast<char*>(text.data()), text.size(), YYJSON_READ_NOFLAG, nullptr, &err));
}

std::string write_val(yyjson_val* value)
{
    std::size_t length = 0;
    TextPtr text(yyjson_val_write(value, YYJSON_WRITE_NOFLAG, &length));

    if (!text) throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerInternal, "JSON write failed");
    return std::string(text.get(), length);
}

std::string write_mut(yyjson_mut_doc* doc)
{
    std::size_t length = 0;
    TextPtr text(yyjson_mut_write(doc, YYJSON_WRITE_NOFLAG, &length));

    if (!text) throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerInternal, "JSON write failed");
    return std::string(text.get(), length);
}

} // namespace

/* ------------------------------- Json ------------------------------- */

xnote::server::Json::Json(xnote::server::Json&& other) noexcept
: _doc{other._doc}
{
    other._doc = nullptr;
}

xnote::server::Json& xnote::server::Json::operator=(xnote::server::Json&& other) noexcept
{
    if (this == &other) return *this;
    yyjson_doc_free(this->_doc);
    this->_doc = other._doc;
    other._doc = nullptr;
    return *this;
}

xnote::server::Json::~Json() noexcept
{
    yyjson_doc_free(this->_doc);
}

xnote::server::Json xnote::server::Json::parse(const std::string_view text, const std::size_t maxSize, const std::size_t maxDepth)
{
    xnote::server::Json json;
    yyjson_read_err err;

    if (text.size() > maxSize) throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerPayloadTooLarge, "limit: " + std::to_string(maxSize) + " bytes");
    if (depth_of(text) > maxDepth) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "JSON nested deeper than " + std::to_string(maxDepth));
    json._doc = yyjson_read_opts(const_cast<char*>(text.data()), text.size(), YYJSON_READ_NOFLAG, nullptr, &err);
    if (json._doc == nullptr) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "invalid JSON at byte " + std::to_string(err.pos));
    if (yyjson_doc_get_val_count(json._doc) > XNOTE_MAX_VALUES) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "JSON with too many values");
    return json;
}

bool xnote::server::Json::isObject(void) const // xstyle: ignore CPP-SINGLE-STATEMENT (keeps the library include out of the header)
{
    return this->_doc != nullptr && yyjson_is_obj(yyjson_doc_get_root(this->_doc));
}

bool xnote::server::Json::isObject(const std::string_view key) const
{
    if (!this->isObject()) return false;
    return yyjson_is_obj(yyjson_obj_getn(yyjson_doc_get_root(this->_doc), key.data(), key.size()));
}

bool xnote::server::Json::has(const std::string_view key) const
{
    if (!this->isObject()) return false;
    return yyjson_obj_getn(yyjson_doc_get_root(this->_doc), key.data(), key.size()) != nullptr;
}

std::optional<std::string> xnote::server::Json::getString(const std::string_view key) const
{
    yyjson_val* value = nullptr;

    if (!this->isObject()) return std::nullopt;
    value = yyjson_obj_getn(yyjson_doc_get_root(this->_doc), key.data(), key.size());
    if (!yyjson_is_str(value)) return std::nullopt;
    return std::string(yyjson_get_str(value), yyjson_get_len(value));
}

std::optional<std::int64_t> xnote::server::Json::getInt(const std::string_view key) const
{
    yyjson_val* value = nullptr;

    if (!this->isObject()) return std::nullopt;
    value = yyjson_obj_getn(yyjson_doc_get_root(this->_doc), key.data(), key.size());
    if (!yyjson_is_int(value)) return std::nullopt;
    return yyjson_get_sint(value);
}

std::optional<std::string> xnote::server::Json::getRaw(const std::string_view key) const
{
    yyjson_val* value = nullptr;

    if (!this->isObject()) return std::nullopt;
    value = yyjson_obj_getn(yyjson_doc_get_root(this->_doc), key.data(), key.size());
    if (value == nullptr) return std::nullopt;
    return write_val(value);
}

std::string xnote::server::Json::escape(const std::string_view text)
{
    static const char* hex = "0123456789abcdef";
    std::string out = "\"";

    out.reserve(text.size() + 2);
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
                    out += hex[(c >> 4) & 0xF];
                    out += hex[c & 0xF];
                } else out += c;
                break;
        }
    }
    out += '"';
    return out;
}

std::string xnote::server::Json::pick(const std::string_view json, const std::vector<std::string>& keys)
{
    DocPtr doc = read_doc(json);
    MutPtr out(yyjson_mut_doc_new(nullptr));
    yyjson_mut_val* root = nullptr;

    if (!doc || !yyjson_is_obj(yyjson_doc_get_root(doc.get())) || !out) return std::string(json);
    root = yyjson_mut_obj(out.get());
    yyjson_mut_doc_set_root(out.get(), root);
    for (const std::string& key: keys) {
        yyjson_val* value = yyjson_obj_getn(yyjson_doc_get_root(doc.get()), key.data(), key.size());

        if (value == nullptr) continue;
        yyjson_mut_obj_add(root, yyjson_mut_strncpy(out.get(), key.data(), key.size()), yyjson_val_mut_copy(out.get(), value));
    }
    return write_mut(out.get());
}

std::string xnote::server::Json::mergePatch(const std::string_view target, const std::string_view patch)
{
    DocPtr from = read_doc(target);
    DocPtr with = read_doc(patch);
    MutPtr out(yyjson_mut_doc_new(nullptr));
    yyjson_mut_val* root = nullptr;

    if (!from || !with || !out) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "merge patch of invalid JSON");
    root = yyjson_merge_patch(out.get(), yyjson_doc_get_root(from.get()), yyjson_doc_get_root(with.get()));
    if (root == nullptr) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "merge patch failed");
    yyjson_mut_doc_set_root(out.get(), root);
    return write_mut(out.get());
}

std::string xnote::server::Json::data(const std::string_view json, const std::uint64_t rev)
{
    std::string out = "{\"data\":";

    out += json;
    out += ",\"rev\":" + std::to_string(rev) + "}";
    return out;
}

std::string xnote::server::Json::error(const std::string_view code, const std::string_view message, const std::string_view infoJson)
{
    std::string out = "{\"error\":{\"code\":" + xnote::server::Json::escape(code) + ",\"message\":" + xnote::server::Json::escape(message) + ",\"info\":";

    out += infoJson.empty() ? std::string_view("null") : infoJson;
    out += "}}";
    return out;
}
