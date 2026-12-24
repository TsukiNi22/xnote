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
##  @file Managers.cpp

File Description:
##  1Password 1pux and Proton Pass JSON
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/vault/Formats.hpp" // 1Password (.1pux) and Proton Pass (JSON)
#define _Exception
#include <functional>

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::json::Doc;
using xnote::transfer::vault::Field;
using xnote::transfer::vault::Item;
using xnote::transfer::vault::jsonText;
using xnote::transfer::vault::jsonList;
using xnote::transfer::vault::jsonPut;
using xnote::transfer::vault::parseJson;
using xnote::transfer::vault::totpSeed;

namespace {
void proton_field(Item& item, yyjson_mut_val* extra)
{
    yyjson_mut_val* data = Doc::member(extra, "data");
    const std::string type = jsonText(extra, "type");

    if (type == "totp" && item.totp.empty()) item.totp = totpSeed(jsonText(data, "totpUri"));
    else item.fields.push_back({jsonText(extra, "fieldName"), jsonText(data, type == "totp" ? "totpUri" : "content"), type != "text"});
}

// One section field of 1Password: its value is an object with one member naming the type
void onepux_field(Item& item, yyjson_mut_val* field)
{
    yyjson_mut_val* value = Doc::member(field, "value");

    if (!yyjson_mut_is_obj(value)) return;
    if (!jsonText(value, "totp").empty() && item.totp.empty()) {
        item.totp = totpSeed(jsonText(value, "totp"));
        return;
    }
    for (const char* type: {"string", "concealed", "url", "email", "phone", "creditCardNumber", "creditCardType", "totp", "date", "monthYear", "menu"}) {
        const std::string text = jsonText(value, type);

        if (text.empty()) continue;
        item.fields.push_back({jsonText(field, "title"), text, std::string_view(type) == "concealed" || std::string_view(type) == "creditCardNumber"});
        return;
    }
}
} // namespace

std::vector<Item> xnote::transfer::vault::onepux::read(const std::string_view exportData)
{
    const Doc doc = parseJson(exportData, "1pux");
    std::vector<Item> items;

    if (Doc::member(doc.root(), "accounts") == nullptr) throw ErrorException(ExternalCode::TransferInvalidFile, "1pux: no accounts");
    for (yyjson_mut_val* account: jsonList(doc.root(), "accounts"))
        for (yyjson_mut_val* vault: jsonList(account, "vaults"))
            for (yyjson_mut_val* entry: jsonList(vault, "items")) {
                yyjson_mut_val* overview = Doc::member(entry, "overview");
                yyjson_mut_val* details = Doc::member(entry, "details");
                const std::string category = jsonText(entry, "categoryUuid");
                Item item;

                item.type = category == "002" ? "card" : category == "003" ? "note" : "account";
                item.folder = jsonText(Doc::member(vault, "attrs"), "name");
                item.title = jsonText(overview, "title");
                item.url = jsonText(overview, "url");
                for (yyjson_mut_val* tag: jsonList(overview, "tags"))
                    if (yyjson_mut_is_str(tag)) item.tags.push_back(yyjson_mut_get_str(tag));
                item.notes = jsonText(details, "notesPlain");
                item.password = jsonText(details, "password");
                for (yyjson_mut_val* field: jsonList(details, "loginFields")) {
                    if (jsonText(field, "designation") == "username") item.user = jsonText(field, "value");
                    if (jsonText(field, "designation") == "password") item.password = jsonText(field, "value");
                }
                for (yyjson_mut_val* section: jsonList(details, "sections"))
                    for (yyjson_mut_val* field: jsonList(section, "fields"))
                        onepux_field(item, field);
                items.push_back(std::move(item));
            }
    return items;
}

std::string xnote::transfer::vault::onepux::write(const std::vector<Item>& items)
{
    const Doc doc = parseJson("{}", "1pux");
    yyjson_mut_doc* d = doc.get();
    yyjson_mut_val* account = yyjson_mut_arr_add_obj(d, yyjson_mut_obj_add_arr(d, doc.root(), "accounts"));
    yyjson_mut_val* attrs = yyjson_mut_obj_add_obj(d, account, "attrs");
    yyjson_mut_val* vault = yyjson_mut_arr_add_obj(d, yyjson_mut_obj_add_arr(d, account, "vaults"));
    yyjson_mut_val* vaultAttrs = yyjson_mut_obj_add_obj(d, vault, "attrs");
    yyjson_mut_val* list = yyjson_mut_obj_add_arr(d, vault, "items");
    std::size_t number = 0;

    jsonPut(d, attrs, "accountName", "xnote");
    jsonPut(d, vaultAttrs, "uuid", "xnote");
    jsonPut(d, vaultAttrs, "name", "xnote");
    for (const Item& item: items) {
        yyjson_mut_val* entry = yyjson_mut_arr_add_obj(d, list);
        yyjson_mut_val* overview = yyjson_mut_obj_add_obj(d, entry, "overview");
        yyjson_mut_val* details = yyjson_mut_obj_add_obj(d, entry, "details");
        yyjson_mut_val* tags = yyjson_mut_obj_add_arr(d, overview, "tags");
        yyjson_mut_val* logins = yyjson_mut_obj_add_arr(d, details, "loginFields");
        yyjson_mut_val* section = yyjson_mut_arr_add_obj(d, yyjson_mut_obj_add_arr(d, details, "sections"));
        yyjson_mut_val* fields = yyjson_mut_obj_add_arr(d, section, "fields");

        jsonPut(d, entry, "uuid", "item-" + std::to_string(++number));
        jsonPut(d, entry, "categoryUuid", item.type == "card" ? "002" : item.type == "note" ? "003" : "001");
        jsonPut(d, overview, "title", item.title);
        jsonPut(d, overview, "url", item.url);
        for (const std::string& tag: item.tags)
            yyjson_mut_arr_add_strncpy(d, tags, tag.data(), tag.size());
        for (const auto &[name, value]: {std::pair{"username", &item.user}, std::pair{"password", &item.password}}) {
            yyjson_mut_val* field = yyjson_mut_arr_add_obj(d, logins);

            jsonPut(d, field, "designation", name);
            jsonPut(d, field, "name", name);
            jsonPut(d, field, "fieldType", std::string_view(name) == "password" ? "P" : "T");
            jsonPut(d, field, "value", *value);
        }
        jsonPut(d, details, "notesPlain", item.notes);
        jsonPut(d, section, "title", "");
        jsonPut(d, section, "name", "fields");
        const std::function<void(const std::string_view, const char*, const std::string_view)> add = [&](const std::string_view title, const char* type, const std::string_view value) -> void {
            yyjson_mut_val* field = yyjson_mut_arr_add_obj(d, fields);

            jsonPut(d, field, "title", title);
            jsonPut(d, field, "id", "field-" + std::to_string(yyjson_mut_arr_size(fields)));
            jsonPut(d, yyjson_mut_obj_add_obj(d, field, "value"), type, value);
        };

        if (!item.totp.empty()) add("one-time password", "totp", item.totp);
        for (const Field& field: item.fields)
            add(field.label, field.secret ? "concealed" : "string", field.value);
    }
    return doc.write();
}

std::vector<Item> xnote::transfer::vault::proton::read(const std::string_view text)
{
    const Doc doc = parseJson(text, "Proton Pass");
    std::vector<Item> items;

    if (Doc::flag(doc.root(), "encrypted")) throw ErrorException(ExternalCode::TransferUnsupported, "Proton Pass: export it without PGP encryption");
    if (Doc::member(doc.root(), "vaults") == nullptr) throw ErrorException(ExternalCode::TransferInvalidFile, "Proton Pass: no vaults");
    for (yyjson_mut_val* vault: jsonList(doc.root(), "vaults"))
        for (yyjson_mut_val* entry: jsonList(vault, "items")) {
            yyjson_mut_val* data = Doc::member(entry, "data");
            yyjson_mut_val* meta = Doc::member(data, "metadata");
            yyjson_mut_val* content = Doc::member(data, "content");
            const std::string type = jsonText(data, "type");
            Item item;

            item.type = type == "note" ? "note" : type == "creditCard" ? "card" : "account";
            item.folder = jsonText(vault, "name");
            item.title = jsonText(meta, "name");
            item.notes = jsonText(meta, "note");
            item.user = jsonText(content, "itemUsername").empty() ? jsonText(content, "itemEmail") : jsonText(content, "itemUsername");
            if (item.user != jsonText(content, "itemEmail") && !jsonText(content, "itemEmail").empty()) item.fields.push_back({"Email", jsonText(content, "itemEmail"), false});
            item.password = jsonText(content, "password");
            item.totp = totpSeed(jsonText(content, "totpUri"));
            for (yyjson_mut_val* url: jsonList(content, "urls")) {
                if (!yyjson_mut_is_str(url)) continue;
                if (item.url.empty()) item.url = yyjson_mut_get_str(url);
                else item.fields.push_back({"URL", yyjson_mut_get_str(url), false});
            }
            for (const char* name: {"cardholderName", "number", "expirationDate", "verificationNumber", "pin"})
                if (!jsonText(content, name).empty()) item.fields.push_back({name, jsonText(content, name), std::string_view(name) != "cardholderName" && std::string_view(name) != "expirationDate"});
            for (yyjson_mut_val* extra: jsonList(data, "extraFields"))
                proton_field(item, extra);
            items.push_back(std::move(item));
        }
    return items;
}

std::string xnote::transfer::vault::proton::write(const std::vector<Item>& items)
{
    const Doc doc = parseJson("{\"version\":\"1.0.0\",\"encrypted\":false}", "Proton Pass");
    yyjson_mut_doc* d = doc.get();
    yyjson_mut_val* vault = yyjson_mut_obj_add_obj(d, yyjson_mut_obj_add_obj(d, doc.root(), "vaults"), "xnote");
    yyjson_mut_val* list = yyjson_mut_obj_add_arr(d, vault, "items");

    jsonPut(d, vault, "name", "xnote");
    for (const Item& item: items) {
        yyjson_mut_val* entry = yyjson_mut_arr_add_obj(d, list);
        yyjson_mut_val* data = yyjson_mut_obj_add_obj(d, entry, "data");
        yyjson_mut_val* meta = yyjson_mut_obj_add_obj(d, data, "metadata");
        yyjson_mut_val* content = yyjson_mut_obj_add_obj(d, data, "content");
        yyjson_mut_val* extras = yyjson_mut_obj_add_arr(d, data, "extraFields");

        yyjson_mut_obj_add_int(d, entry, "state", 1);
        jsonPut(d, data, "type", item.type == "note" ? "note" : "login");
        jsonPut(d, meta, "name", item.title);
        jsonPut(d, meta, "note", item.notes);
        jsonPut(d, content, "itemUsername", item.user);
        jsonPut(d, content, "password", item.password);
        jsonPut(d, content, "totpUri", item.totp.empty() ? std::string() : "otpauth://totp/xnote?secret=" + item.totp);
        yyjson_mut_val* urls = yyjson_mut_obj_add_arr(d, content, "urls");

        if (!item.url.empty()) yyjson_mut_arr_add_strncpy(d, urls, item.url.data(), item.url.size());
        for (const Field& field: item.fields) {
            yyjson_mut_val* extra = yyjson_mut_arr_add_obj(d, extras);

            jsonPut(d, extra, "fieldName", field.label);
            jsonPut(d, extra, "type", field.secret ? "hidden" : "text");
            jsonPut(d, yyjson_mut_obj_add_obj(d, extra, "data"), "content", field.value);
        }
    }
    return doc.write();
}
