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
##  @file Record.cpp

File Description:
##  Profiler records: checks and last change per value
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/profiler/record/Record.hpp"
#include "xnote/profiler/date/Date.hpp"
#include "xnote/core/json/Doc.hpp"
#include <algorithm>
#include <optional>
#include <array>

using xnote::json::Doc;

namespace {

constexpr std::size_t VALUE_MAX = 512;
constexpr std::array<std::string_view, 8> ENTITY_TYPES = {"person", "org", "place", "account", "phone", "email", "domain", "ip"};
constexpr std::array<std::string_view, 3> RELIABILITIES = {"verified", "probable", "rumor"};

[[noreturn]] void refuse(const std::string& rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::ProfilerInvalidRecord, rule);
}

// The text of a member, empty when absent or null; another type is refused
std::string_view text_of(yyjson_mut_val* object, const std::string_view key)
{
    yyjson_mut_val* value = Doc::member(object, key);

    if (value == nullptr || yyjson_mut_is_null(value)) return {};
    if (!yyjson_mut_is_str(value)) refuse(std::string(key) + " must be a text");
    return std::string_view(yyjson_mut_get_str(value), yyjson_mut_get_len(value));
}

std::string_view required(yyjson_mut_val* object, const std::string_view key)
{
    const std::string_view value = text_of(object, key);

    if (value.empty() || value.size() > VALUE_MAX) refuse(std::string(key) + " is required, 512 bytes at most");
    return value;
}

void check_date(yyjson_mut_val* object, const std::string_view key)
{
    const std::string_view value = text_of(object, key);

    if (!value.empty() && !xnote::profiler::date::parse(value)) refuse(std::string(key) + " must be YYYY, YYYY-MM or YYYY-MM-DD");
}

// The array of a member, nullptr when absent
yyjson_mut_val* list_of(yyjson_mut_val* object, const std::string_view key)
{
    yyjson_mut_val* value = Doc::member(object, key);

    if (value == nullptr || yyjson_mut_is_null(value)) return nullptr;
    if (!yyjson_mut_is_arr(value)) refuse(std::string(key) + " must be a list");
    return value;
}

void check_texts(yyjson_mut_val* object, const std::string_view key)
{
    yyjson_mut_val* list = list_of(object, key);
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;

    if (list == nullptr) return;
    yyjson_mut_arr_foreach(list, index, count, item)
        if (!yyjson_mut_is_str(item)) refuse(std::string(key) + " holds texts only");
}

// The value of an attribute: a text, or a text by language (compared as written)
std::string value_of(yyjson_mut_val* attr)
{
    yyjson_mut_val* value = Doc::member(attr, "value");
    yyjson_mut_val* name = nullptr;
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;

    if (value == nullptr || !yyjson_mut_is_obj(value)) return std::string(text_of(attr, "value"));
    yyjson_mut_obj_foreach(value, index, count, name, item)
        if (!yyjson_mut_is_str(item)) refuse("value by language holds texts only");
    return Doc::write(value);
}

// The attribute of previous with the same key and value
yyjson_mut_val* same_attr(yyjson_mut_val* attrs, const std::string_view key, const std::string_view value)
{
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;

    if (!yyjson_mut_is_arr(attrs)) return nullptr;
    yyjson_mut_arr_foreach(attrs, index, count, item)
        if (yyjson_mut_is_obj(item) && Doc::text(item, "key") == key && value_of(item) == value) return item;
    return nullptr;
}

// date and author of one attribute: given, else those of the unchanged value, else now
void stamp(yyjson_mut_doc* doc, yyjson_mut_val* attr, yyjson_mut_val* before, const std::string_view member, const std::string_view now)
{
    if (!text_of(attr, member).empty()) return;
    const std::optional<std::string_view> kept = before == nullptr ? std::nullopt : Doc::text(before, member);
    const std::string_view value = kept && !kept->empty() ? *kept : now;

    Doc::set(doc, attr, member, yyjson_mut_strncpy(doc, value.data(), value.size()));
}

void entity(const Doc& doc, yyjson_mut_val* root, yyjson_mut_val* previous, const std::string_view author, const std::string_view today)
{
    yyjson_mut_val* attrs = nullptr;
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;

    (void)required(root, "name");
    if (std::find(ENTITY_TYPES.begin(), ENTITY_TYPES.end(), required(root, "type")) == ENTITY_TYPES.end()) refuse("type must be person, org, place, account, phone, email, domain or ip");
    check_date(root, "born");
    check_texts(root, "aliases");
    check_texts(root, "tags");
    attrs = list_of(root, "attrs");
    if (attrs == nullptr) return;
    yyjson_mut_arr_foreach(attrs, index, count, item) {
        if (!yyjson_mut_is_obj(item)) refuse("attrs holds objects only");
        const std::string_view key = required(item, "key");
        const std::string value = value_of(item);
        yyjson_mut_val* before = previous == nullptr ? nullptr : same_attr(Doc::member(previous, "attrs"), key, value);

        check_date(item, "date");
        stamp(doc.get(), item, before, "date", today);
        stamp(doc.get(), item, before, "author", author);
    }
}

void relation(yyjson_mut_val* root)
{
    if (required(root, "from") == required(root, "to")) refuse("a relation links two different entities");
    (void)required(root, "type");
    check_date(root, "since");
}

void event(yyjson_mut_val* root)
{
    const std::string_view time = text_of(root, "time");

    (void)required(root, "date");
    check_date(root, "date");
    if (!time.empty() && !(time.size() == 5 && time[2] == ':' && time[0] >= '0' && time[0] <= '2' && time[1] >= '0' && time[1] <= '9'
        && time[3] >= '0' && time[3] <= '5' && time[4] >= '0' && time[4] <= '9' && time.substr(0, 2) <= "23")) refuse("time must be HH:MM");
    check_texts(root, "entities");
}

void source(yyjson_mut_val* root)
{
    yyjson_mut_val* title = Doc::member(root, "title");
    const std::string_view reliability = text_of(root, "reliability");

    if (!yyjson_mut_is_obj(title)) (void)required(root, "title");
    check_date(root, "date");
    if (!reliability.empty() && std::find(RELIABILITIES.begin(), RELIABILITIES.end(), reliability) == RELIABILITIES.end()) refuse("reliability must be verified, probable or rumor");
}

}

std::string xnote::profiler::record::stored(const std::string_view kind, const std::string_view previous, const std::string_view incoming, const std::string_view author, const std::string_view today)
{
    const std::optional<Doc> doc = Doc::parse(incoming);
    const std::optional<Doc> old = previous.empty() ? std::nullopt : Doc::parse(previous);

    if (!doc) refuse("the record must be an object");
    yyjson_mut_val* root = doc->root();

    if (kind == "entities") entity(*doc, root, old ? old->root() : nullptr, author, today);
    else if (kind == "relations") relation(root);
    else if (kind == "events") event(root);
    else if (kind == "sources") source(root);
    return doc->write();
}
