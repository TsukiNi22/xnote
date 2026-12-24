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
##  @file Convert.cpp

File Description:
##  Records of one mode to another
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/notebook/content/Page.hpp" // xnote::notebook::Page
#include "xnote/transfer/format/Text.hpp"  // xnote::transfer::format::text
#include "xnote/migration/Migration.hpp"
#include "xnote/transfer/vault/Item.hpp"   // xnote::transfer::vault::itemsOf
#include "xnote/core/json/Doc.hpp"         // xnote::json::Doc
#include "xnote/crypto/Random.hpp"         // xnote::crypto::random
#define _Exception
#include <functional>
#include <yyjson.h>                        // yyjson_mut_obj_add_strncpy
#include <map>                             // std::map
#include <set>                             // std::set

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::transfer::Dataset;
using xnote::storage::Record;
using xnote::notebook::Page;
using xnote::json::Doc;
namespace text = xnote::transfer::format::text;

namespace {
using Members = std::vector<std::pair<const char*, std::string>>;

std::string object(const Members& members, const std::vector<std::string>& tags = {})
{
    const std::optional<Doc> doc = Doc::parse("{}");

    for (const auto &[key, value]: members)
        if (!value.empty()) yyjson_mut_obj_add_strncpy(doc->get(), doc->root(), key, value.data(), value.size());
    if (!tags.empty()) {
        yyjson_mut_val* list = yyjson_mut_obj_add_arr(doc->get(), doc->root(), "tags");

        for (const std::string& tag: tags)
            yyjson_mut_arr_add_strncpy(doc->get(), list, tag.data(), tag.size());
    }
    return doc->write();
}

void add(Dataset& out, const char* kind, std::string data, std::string id = "")
{
    Record record;

    record.kind = kind;
    record.id = std::move(id);
    record.data = std::move(data);
    out.records.push_back(std::move(record));
}

std::string lines_of(const Record& record)
{
    std::string out;
    const std::string body = text::body(record);

    if (!body.empty()) out += body + "\n\n";
    for (const auto &[key, value]: text::details(record))
        if (key != "reliability" && key != "from" && key != "to" && key != "entities") out += "- " + key + ": " + value + "\n";
    return out;
}

// Profiler -> Notebook: one page per entity with its events and links, one per source and finding, a page for the rest
void flatten(const Dataset& source, Dataset& out)
{
    std::map<std::string, std::string> names; // entity id -> title
    std::map<std::string, std::string> events;
    std::map<std::string, std::string> links;
    std::string timeline;

    for (const Record& record: source.records)
        if (record.kind == "entities") names[record.id] = text::title(record);
    for (const Record& record: source.records) {
        if (record.kind == "relations") {
            const std::string from = Page::string(record.data, "from");
            const std::string to = Page::string(record.data, "to");

            if (!names.contains(from) || !names.contains(to)) continue;
            links[from] += "- [[" + names.at(to) + "]] (" + Page::string(record.data, "type") + ")\n";
            links[to] += "- [[" + names.at(from) + "]]\n";
        } else if (record.kind == "events") {
            const std::string line = "- " + Page::string(record.data, "date") + " " + text::title(record) + "\n";
            const std::vector<std::string> entities = Page::list(record.data, "entities");
            bool placed = false;

            for (const std::string& id: entities) {
                if (!names.contains(id)) continue;
                events[id] += line;
                placed = true;
            }
            if (!placed) timeline += line;
        }
    }
    for (const Record& record: source.records) {
        if (record.kind == "relations" || record.kind == "events") continue;
        std::string body = lines_of(record);

        if (events.contains(record.id)) body += "\n## Events\n\n" + events.at(record.id);
        if (links.contains(record.id)) body += "\n## Links\n\n" + links.at(record.id);
        const std::string type = record.kind == "entities" ? Page::string(record.data, "type") : record.kind;

        add(out, "pages", object({{"title", text::title(record)}, {"body", body}}, type.empty() ? std::vector<std::string>() : std::vector<std::string>{type}));
    }
    if (!timeline.empty()) add(out, "pages", object({{"title", "Timeline"}, {"body", timeline}}));
}

// The titles a body points at with [[title]] or [[title|label]]
std::set<std::string> links_of(const std::string& body)
{
    std::set<std::string> out;

    for (std::size_t at = body.find("[["); at != std::string::npos; at = body.find("[[", at + 2)) {
        const std::size_t end = body.find("]]", at + 2);

        if (end == std::string::npos) break;
        const std::string inside = body.substr(at + 2, end - at - 2);

        out.insert(inside.substr(0, inside.find_first_of("|#")));
    }
    return out;
}

std::string fresh_id(void)
{
    static constexpr std::string_view HEX = "0123456789abcdef";
    std::string out;

    for (const std::uint8_t byte: xnote::crypto::random::bytes(16)) {
        out.push_back(HEX[byte >> 4]);
        out.push_back(HEX[byte & 15]);
    }
    return out;
}

// Notebook -> Profiler: pages (and the other records) are documents (sources), journal days are events, links relations
void documents(const Dataset& source, Dataset& out)
{
    std::map<std::string, std::string> pages; // title -> new id

    for (const Record& record: source.records)
        if (record.kind == "pages") pages.emplace(text::title(record), fresh_id());
    for (const Record& record: source.records) {
        const std::string title = text::title(record);
        const std::string date = record.kind == "journal" ? Page::string(record.data, "date") : "";

        if (!date.empty()) add(out, "events", object({{"date", date}, {"title", title}, {"note", text::body(record)}}));
        else add(out, "sources", object({{"title", title}, {"note", lines_of(record)}}), record.kind == "pages" ? pages.at(title) : "");
    }
    for (const Record& record: source.records) {
        if (record.kind != "pages") continue;
        const std::string from = pages.at(text::title(record));

        for (const std::string& target: links_of(text::body(record))) {
            const auto found = pages.find(target);

            if (found != pages.end() && found->second != from) add(out, "relations", object({{"from", from}, {"to", found->second}, {"type", "link"}}));
        }
    }
    if (!source.attachments.empty()) out.warnings.push_back("the media of the notebook are not carried over");
}

void secrets(const Dataset& source, Dataset& out)
{
    for (const xnote::transfer::vault::Item& item: xnote::transfer::vault::itemsOf(source)) {
        std::string body;
        const std::function<void(const std::string&, const std::string&)> addLine = [&body](const std::string& label, const std::string& value) -> void {
            if (!value.empty()) body += "- " + label + ": " + value + "\n";
        };

        addLine("type", item.type);
        addLine("folder", item.folder);
        addLine("user", item.user);
        addLine("password", item.password);
        addLine("url", item.url);
        addLine("totp", item.totp);
        for (const xnote::transfer::vault::Field& field: item.fields)
            addLine(field.label, field.value);
        if (!item.notes.empty()) body += "\n" + item.notes + "\n";
        add(out, "pages", object({{"title", item.title}, {"body", body}}, item.tags));
    }
}
} // namespace

Dataset xnote::migration::convert(const Dataset& source, const std::string_view to)
{
    Dataset out;

    out.mode = std::string(to);
    out.name = source.name;
    if (source.mode == "profiler" && to == "notebook") flatten(source, out);
    else if (source.mode == "notebook" && to == "profiler") documents(source, out);
    else if (source.mode == "vault" && to == "notebook") secrets(source, out);
    else throw ErrorException(ExternalCode::MigrationImpossible, source.mode + " to " + std::string(to));
    return out;
}
