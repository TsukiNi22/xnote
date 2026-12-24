/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Item.cpp

File Description:
##  Records to vault entries and back
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/vault/Item.hpp"
#define _Exception
#include <functional>
#include <algorithm>       // std::find
#include <array>           // std::array

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::transfer::vault::Field;
using xnote::transfer::vault::Item;
using xnote::json::Doc;

namespace {
constexpr std::array<std::string_view, 10> TYPES = {"account", "totp", "apikey", "document", "ssh", "gpg", "seed", "card", "wifi", "note"};
constexpr std::array<std::string_view, 7> ALWAYS_SECRET = {"password", "private", "privatekey", "pin", "cvv", "seed", "phrase"};

std::string key_of(const std::string_view label, std::vector<std::string>& used)
{
    std::string key;

    for (const char c: label)
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) key += c;
        else if (c >= 'A' && c <= 'Z') key += static_cast<char>(c - 'A' + 'a');
    if (key.empty() || key == "totp" || key == "notes") key = "field";
    key = key.substr(0, 24);
    std::string unique = key;

    for (int i = 2; std::find(used.begin(), used.end(), unique) != used.end(); i++)
        unique = key + std::to_string(i);
    used.push_back(unique);
    return unique;
}
} // namespace

xnote::json::Doc xnote::transfer::vault::parseJson(const std::string_view text, const char* format)
{
    std::optional<Doc> doc = Doc::parse(text);

    if (!doc) throw ErrorException(ExternalCode::TransferInvalidFile, std::string(format) + ": not a JSON object");
    return std::move(*doc);
}

std::string xnote::transfer::vault::jsonText(yyjson_mut_val* object, const std::string_view key)
{
    yyjson_mut_val* value = object == nullptr ? nullptr : Doc::member(object, key);

    if (yyjson_mut_is_str(value)) return {yyjson_mut_get_str(value), yyjson_mut_get_len(value)};
    if (yyjson_mut_is_int(value)) return std::to_string(yyjson_mut_get_sint(value));
    return {};
}

std::vector<yyjson_mut_val*> xnote::transfer::vault::jsonList(yyjson_mut_val* object, const std::string_view key)
{
    yyjson_mut_val* value = object == nullptr ? nullptr : Doc::member(object, key);
    std::vector<yyjson_mut_val*> out;

    if (yyjson_mut_is_arr(value)) {
        yyjson_mut_arr_iter it = yyjson_mut_arr_iter_with(value);

        for (yyjson_mut_val* item = yyjson_mut_arr_iter_next(&it); item != nullptr; item = yyjson_mut_arr_iter_next(&it))
            out.push_back(item);
    } else if (yyjson_mut_is_obj(value)) {
        yyjson_mut_obj_iter it = yyjson_mut_obj_iter_with(value);

        for (yyjson_mut_val* name = yyjson_mut_obj_iter_next(&it); name != nullptr; name = yyjson_mut_obj_iter_next(&it))
            out.push_back(yyjson_mut_obj_iter_get_val(name));
    }
    return out;
}

std::string xnote::transfer::vault::totpSeed(const std::string_view value)
{
    std::string_view seed = value;
    std::string out;

    if (value.starts_with("otpauth://")) {
        const std::size_t at = value.find("secret=");

        seed = at == std::string_view::npos ? std::string_view() : value.substr(at + 7, value.find('&', at + 7) - at - 7);
    }
    for (const char c: seed)
        if (c != ' ') out += c;
    return out;
}

std::vector<Item> xnote::transfer::vault::itemsOf(const xnote::transfer::Dataset& dataset)
{
    std::vector<Item> items;

    for (const xnote::storage::Record& record: dataset.records) {
        if (record.kind != "entries" || record.deleted) continue;
        const Doc doc = xnote::transfer::vault::parseJson(record.data, "entry");
        yyjson_mut_val* root = doc.root();
        Item item;

        item.type = jsonText(root, "type").empty() ? "account" : jsonText(root, "type");
        item.title = jsonText(root, "title");
        item.folder = jsonText(root, "folder");
        item.notes = jsonText(root, "notes");
        item.totp = jsonText(Doc::member(root, "totp"), "secret");
        for (yyjson_mut_val* tag: jsonList(root, "tags"))
            if (yyjson_mut_is_str(tag)) item.tags.push_back(yyjson_mut_get_str(tag));
        for (yyjson_mut_val* field: jsonList(root, "fields")) {
            const std::string key = jsonText(field, "key");
            const std::string value = jsonText(field, "value");

            if (key == "user" && item.user.empty()) item.user = value;
            else if (key == "password" && item.password.empty()) item.password = value;
            else if (key == "url" && item.url.empty()) item.url = value;
            else if (!value.empty()) item.fields.push_back({jsonText(field, "label").empty() ? key : jsonText(field, "label"), value, Doc::flag(field, "secret")});
        }
        items.push_back(std::move(item));
    }
    return items;
}

void xnote::transfer::vault::append(xnote::transfer::Dataset& dataset, const std::vector<Item>& items)
{
    for (const Item& item: items) {
        const Doc doc = xnote::transfer::vault::parseJson("{}", "entry");
        yyjson_mut_doc* d = doc.get();
        yyjson_mut_val* root = doc.root();
        std::vector<std::string> used;

        jsonPut(d, root, "type", std::find(TYPES.begin(), TYPES.end(), item.type) == TYPES.end() ? "account" : item.type);
        jsonPut(d, root, "title", item.title.empty() ? (item.url.empty() ? "Untitled" : item.url) : item.title);
        if (!item.folder.empty()) jsonPut(d, root, "folder", item.folder);
        if (!item.tags.empty()) {
            yyjson_mut_val* tags = yyjson_mut_obj_add_arr(d, root, "tags");

            for (const std::string& tag: item.tags)
                yyjson_mut_arr_add_strncpy(d, tags, tag.data(), tag.size());
        }
        yyjson_mut_val* fields = yyjson_mut_obj_add_arr(d, root, "fields");
        const std::function<void(const std::string&, const std::string&, const bool, const std::string_view)> add = [&](const std::string& label, const std::string& value, const bool secret, const std::string_view name) -> void {
            if (value.empty()) return;
            yyjson_mut_val* field = yyjson_mut_arr_add_obj(d, fields);
            const std::string key = key_of(name.empty() ? std::string_view(label) : name, used);

            jsonPut(d, field, "key", key);
            jsonPut(d, field, "label", label);
            jsonPut(d, field, "value", value);
            yyjson_mut_obj_add_bool(d, field, "secret", secret || std::find(ALWAYS_SECRET.begin(), ALWAYS_SECRET.end(), key) != ALWAYS_SECRET.end());
        };

        add("User", item.user, false, "user");
        add("Password", item.password, true, "password");
        add("URL", item.url, false, "url");
        for (const Field& field: item.fields)
            add(field.label, field.value, field.secret, "");
        if (!item.totp.empty()) {
            yyjson_mut_val* totp = yyjson_mut_obj_add_obj(d, root, "totp");

            jsonPut(d, totp, "secret", item.totp);
        }
        if (!item.notes.empty()) jsonPut(d, root, "notes", item.notes);
        xnote::storage::Record record;

        record.kind = "entries";
        record.data = doc.write();
        dataset.records.push_back(std::move(record));
    }
}
