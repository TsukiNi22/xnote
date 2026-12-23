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
##  @file Media.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobFile.hpp"
#include "xnote/notebook/NotebookType.hpp"
#include "xnote/storage/blobs/Sniff.hpp"
#include "xnote/notebook/content/Media.hpp"
#include <string_view>
#include <algorithm>
#include <optional>
#include <yyjson.h>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace {

using utils::exception::ExternalCode;

constexpr std::size_t TITLE = 256;
constexpr std::size_t CAPTION = 2000;
constexpr std::size_t TAGS = 32;
constexpr std::size_t TAG = 48;
constexpr std::int64_t NUMBER_MAX = 1000000000;

[[noreturn]] void invalid(const std::string_view path, const std::string_view rule)
{
    throw utils::exception::ErrorException(ExternalCode::NotebookInvalid, std::string(path) + ": " + std::string(rule));
}

[[noreturn]] void limit(const std::string_view path, const std::string_view rule)
{
    throw utils::exception::ErrorException(ExternalCode::NotebookLimit, std::string(path) + ": " + std::string(rule));
}

bool has_control(const std::string_view text)
{
    return std::any_of(text.begin(), text.end(), [](const char c) {return static_cast<unsigned char>(c) < 0x20 || c == 0x7f;});
}

std::string trimmed(const std::string_view text)
{
    const std::size_t begin = text.find_first_not_of(" \t\r\n");
    const std::size_t end = text.find_last_not_of(" \t\r\n");

    return begin == std::string_view::npos ? std::string() : std::string(text.substr(begin, end - begin + 1));
}

// a text of one language: trimmed, no control character, 1 byte at least when `required`, `max` bytes at most
std::string text_of(yyjson_val* value, const std::string_view path, const std::size_t max, const bool required)
{
    std::string text;

    if (!yyjson_is_str(value)) invalid(path, "must be a string");
    text = trimmed(std::string_view(yyjson_get_str(value), yyjson_get_len(value)));
    if (has_control(text)) invalid(path, "no control character");
    if (required && text.empty()) invalid(path, "must not be empty");
    if (text.size() > max) limit(path, "over " + std::to_string(max) + " bytes");
    return text;
}

// the key is copied too (a std::string key dies before the document is written)
void put_text(yyjson_mut_doc* out, yyjson_mut_val* object, const std::string& key, const std::string& text)
{
    (void)yyjson_mut_obj_add(object, yyjson_mut_strncpy(out, key.c_str(), key.size()), yyjson_mut_strncpy(out, text.c_str(), text.size()));
}

// a universal string or {"en": ..., "fr": ...}
void add_text(yyjson_mut_doc* out, yyjson_mut_val* root, const char* key, yyjson_val* value, const std::size_t max, const bool required)
{
    const std::string path = key;

    if (yyjson_is_obj(value)) {
        yyjson_mut_val* object = yyjson_mut_obj(out);
        std::size_t index = 0;
        std::size_t max_index = 0;
        yyjson_val* name = nullptr;
        yyjson_val* member = nullptr;

        yyjson_obj_foreach(value, index, max_index, name, member) {
            const std::string lang(yyjson_get_str(name), yyjson_get_len(name));
            const std::string text = text_of(member, path + "." + lang, max, true);

            if (!xnote::notebook::Media::isLang(lang)) invalid(path, "the keys are language codes (en, fr)");
            put_text(out, object, lang, text);
        }
        if (yyjson_mut_obj_size(object) == 0) invalid(path, "needs a language");
        (void)yyjson_mut_obj_add_val(out, root, key, object);
        return;
    }
    const std::string text = text_of(value, path, max, required);

    if (!text.empty()) put_text(out, root, key, text);
}

std::string id_of(yyjson_val* value, const std::string_view path)
{
    if (!yyjson_is_str(value)) invalid(path, "must be a blob id");
    const std::string id(yyjson_get_str(value), yyjson_get_len(value));

    if (!xnote::storage::blobs::BlobFile::isId(id)) invalid(path, "must be 32 lower case hex characters");
    return id;
}

}

bool xnote::notebook::Media::isLang(const std::string_view lang)
{
    return lang.size() >= 2 && lang.size() <= 3 && std::all_of(lang.begin(), lang.end(), [](const char c) {return c >= 'a' && c <= 'z';});
}

bool xnote::notebook::Media::isType(const std::string_view type)
{
    return type == "image" || type == "video" || type == "audio" || type == "gif" || type == "pdf" || type == "model";
}

std::string xnote::notebook::Media::check(const std::string_view json)
{
    yyjson_doc* in = nullptr;
    yyjson_mut_doc* out = yyjson_mut_doc_new(nullptr);
    std::string result;

    if (json.size() > xnote::notebook::Limits::json) limit("data", "over " + std::to_string(xnote::notebook::Limits::json) + " bytes");
    in = yyjson_read(json.data(), json.size(), YYJSON_READ_NOFLAG);
    try {
        if (in == nullptr || out == nullptr || !yyjson_is_obj(yyjson_doc_get_root(in))) invalid("data", "must be a JSON object");
        yyjson_val* root = yyjson_doc_get_root(in);
        yyjson_mut_val* data = yyjson_mut_obj(out);
        std::size_t index = 0;
        std::size_t max_index = 0;
        yyjson_val* name = nullptr;
        yyjson_val* value = nullptr;

        yyjson_mut_doc_set_root(out, data);
        if (yyjson_obj_get(root, "blob") == nullptr) invalid("blob", "is required");
        if (yyjson_obj_get(root, "type") == nullptr) invalid("type", "is required");
        if (yyjson_obj_get(root, "title") == nullptr) invalid("title", "is required");
        yyjson_obj_foreach(root, index, max_index, name, value) {
            const std::string key(yyjson_get_str(name), yyjson_get_len(name));

            if (key == "blob" || key == "poster") {
                if (key == "poster" && yyjson_is_null(value)) continue;
                const std::string id = id_of(value, key);

                put_text(out, data, key, id);
            } else if (key == "type") {
                const std::string type = yyjson_is_str(value) ? std::string(yyjson_get_str(value), yyjson_get_len(value)) : std::string();

                if (!xnote::notebook::Media::isType(type)) invalid("type", "image, video, audio, gif, pdf or model");
                put_text(out, data, "type", type);
            } else if (key == "title") add_text(out, data, "title", value, TITLE, true);
            else if (key == "caption") {
                if (!yyjson_is_null(value)) add_text(out, data, "caption", value, CAPTION, false);
            } else if (key == "tags") {
                yyjson_mut_val* tags = yyjson_mut_arr(out);
                std::size_t i = 0;
                std::size_t i_max = 0;
                yyjson_val* tag = nullptr;

                if (!yyjson_is_arr(value)) invalid("tags", "must be an array");
                if (yyjson_arr_size(value) > TAGS) limit("tags", "over " + std::to_string(TAGS));
                yyjson_arr_foreach(value, i, i_max, tag) {
                    const std::string text = text_of(tag, "tags", TAG, true);

                    (void)yyjson_mut_arr_add_strncpy(out, tags, text.c_str(), text.size());
                }
                (void)yyjson_mut_obj_add_val(out, data, "tags", tags);
            } else if (key == "width" || key == "height" || key == "duration" || key == "pages") {
                if (yyjson_is_null(value)) continue;
                if (!yyjson_is_int(value) || yyjson_get_sint(value) < 0 || yyjson_get_sint(value) > NUMBER_MAX) invalid(key, "must be an integer from 0 to 1000000000");
                (void)yyjson_mut_obj_add(data, yyjson_mut_strncpy(out, key.c_str(), key.size()), yyjson_mut_sint(out, yyjson_get_sint(value)));
            } else (void)yyjson_mut_obj_add(data, yyjson_mut_strncpy(out, key.c_str(), key.size()), yyjson_val_mut_copy(out, value)); // an unknown member stays as it is
        }
        if (yyjson_mut_obj_get(data, "poster") != nullptr && std::string(yyjson_mut_get_str(yyjson_mut_obj_get(data, "poster"))) == yyjson_mut_get_str(yyjson_mut_obj_get(data, "blob"))) invalid("poster", "must be another blob");
        std::size_t length = 0;
        char* text = yyjson_mut_write(out, YYJSON_WRITE_NOFLAG, &length);

        if (text == nullptr) invalid("data", "cannot be written");
        result.assign(text, length);
        std::free(text);
    } catch (...) {
        yyjson_doc_free(in);
        yyjson_mut_doc_free(out);
        throw;
    }
    yyjson_doc_free(in);
    yyjson_mut_doc_free(out);
    return result;
}

std::optional<std::string> xnote::notebook::Media::blobOf(const std::string_view json)
{
    yyjson_doc* doc = yyjson_read(json.data(), json.size(), YYJSON_READ_NOFLAG);
    std::optional<std::string> out;

    if (doc == nullptr) return std::nullopt;
    yyjson_val* value = yyjson_obj_get(yyjson_doc_get_root(doc), "blob");

    if (yyjson_is_str(value)) out = std::string(yyjson_get_str(value), yyjson_get_len(value));
    yyjson_doc_free(doc);
    return out;
}

std::optional<std::string> xnote::notebook::Media::posterOf(const std::string_view json)
{
    yyjson_doc* doc = yyjson_read(json.data(), json.size(), YYJSON_READ_NOFLAG);
    std::optional<std::string> out;

    if (doc == nullptr) return std::nullopt;
    yyjson_val* value = yyjson_obj_get(yyjson_doc_get_root(doc), "poster");

    if (yyjson_is_str(value)) out = std::string(yyjson_get_str(value), yyjson_get_len(value));
    yyjson_doc_free(doc);
    return out;
}
