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
##  @file Dossier.cpp

File Description:
##  Profiler records read for one answer
\**************************************************************/

#include "xnote/profiler/answer/Dossier.hpp"
#include "xnote/core/json/Doc.hpp"
#include <algorithm>
#include <optional>

using xnote::json::Doc;

namespace {

std::string text_of(yyjson_mut_val* object, const std::string_view key)
{
    return std::string(Doc::text(object, key).value_or(std::string_view()));
}

// A value: a text, or a text by language (English first, else the first one)
std::string value_of(yyjson_mut_val* attr)
{
    yyjson_mut_val* value = Doc::member(attr, "value");
    yyjson_mut_val* name = nullptr;
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;

    if (value == nullptr || !yyjson_mut_is_obj(value)) return text_of(attr, "value");
    if (Doc::text(value, "en")) return text_of(value, "en");
    yyjson_mut_obj_foreach(value, index, count, name, item)
        if (yyjson_mut_is_str(item)) return std::string(yyjson_mut_get_str(item), yyjson_mut_get_len(item));
    return std::string();
}

// A title: a text or a text by language, kept as JSON
std::string title_of(yyjson_mut_val* object)
{
    const yyjson_mut_val* title = Doc::member(object, "title");

    return title == nullptr ? std::string("\"\"") : Doc::write(title);
}

std::vector<std::string> texts_of(yyjson_mut_val* object, const std::string_view key)
{
    yyjson_mut_val* list = Doc::member(object, key);
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;
    std::vector<std::string> out;

    if (!yyjson_mut_is_arr(list)) return out;
    yyjson_mut_arr_foreach(list, index, count, item)
        if (yyjson_mut_is_str(item)) out.emplace_back(yyjson_mut_get_str(item), yyjson_mut_get_len(item));
    return out;
}

std::vector<xnote::profiler::Attr> attrs_of(yyjson_mut_val* object)
{
    yyjson_mut_val* list = Doc::member(object, "attrs");
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;
    std::vector<xnote::profiler::Attr> out;

    if (!yyjson_mut_is_arr(list)) return out;
    yyjson_mut_arr_foreach(list, index, count, item)
        if (yyjson_mut_is_obj(item)) out.push_back({text_of(item, "key"), value_of(item), text_of(item, "date"), text_of(item, "author"), text_of(item, "source")});
    return out;
}

int rank_of(const std::string_view reliability)
{
    if (reliability == "verified") return 2;
    return reliability == "rumor" ? 0 : 1;
}

}

xnote::profiler::Dossier::Dossier(const std::vector<xnote::storage::Record>& entities, const std::vector<xnote::storage::Record>& relations, const std::vector<xnote::storage::Record>& events, const std::vector<xnote::storage::Record>& sources)
{
    for (const xnote::storage::Record& record: entities) {
        const std::optional<Doc> doc = Doc::parse(record.data);

        if (!doc) continue;
        yyjson_mut_val* root = doc->root();

        this->_entities.emplace(record.id, xnote::profiler::Entity{record.id, text_of(root, "type"), text_of(root, "name"), text_of(root, "born"), text_of(root, "bornSource"), texts_of(root, "aliases"), texts_of(root, "tags"), attrs_of(root)});
    }
    for (const xnote::storage::Record& record: relations) {
        const std::optional<Doc> doc = Doc::parse(record.data);

        if (!doc) continue;
        yyjson_mut_val* root = doc->root();

        this->_relations.push_back({record.id, text_of(root, "from"), text_of(root, "to"), text_of(root, "type"), text_of(root, "since"), text_of(root, "source")});
    }
    for (const xnote::storage::Record& record: events) {
        const std::optional<Doc> doc = Doc::parse(record.data);

        if (!doc) continue;
        yyjson_mut_val* root = doc->root();

        this->_events.push_back({record.id, text_of(root, "date"), text_of(root, "time"), text_of(root, "kind"), title_of(root), text_of(root, "source"), texts_of(root, "entities")});
    }
    std::stable_sort(this->_events.begin(), this->_events.end(), [](const xnote::profiler::Event& a, const xnote::profiler::Event& b) {
        return a.date != b.date ? a.date < b.date : a.time < b.time;
    });
    for (const xnote::storage::Record& record: sources) {
        const std::optional<Doc> doc = Doc::parse(record.data);

        if (!doc) continue;
        yyjson_mut_val* root = doc->root();

        this->_sources.emplace(record.id, xnote::profiler::Source{record.id, title_of(root), text_of(root, "reliability")});
    }
}

const xnote::profiler::Entity* xnote::profiler::Dossier::entity(const std::string_view id) const
{
    const std::map<std::string, xnote::profiler::Entity, std::less<>>::const_iterator found = this->_entities.find(id);

    return found == this->_entities.end() ? nullptr : &found->second;
}

const xnote::profiler::Source* xnote::profiler::Dossier::source(const std::string_view id) const
{
    const std::map<std::string, xnote::profiler::Source, std::less<>>::const_iterator found = this->_sources.find(id);

    return found == this->_sources.end() ? nullptr : &found->second;
}

std::string xnote::profiler::Dossier::reliability(const std::string_view sourceId) const
{
    const xnote::profiler::Source* found = this->source(sourceId);

    return found == nullptr || found->reliability.empty() ? std::string("probable") : found->reliability;
}

std::vector<std::vector<const xnote::profiler::Attr*>> xnote::profiler::Dossier::fields(const xnote::profiler::Entity& entity)
{
    std::vector<std::vector<const xnote::profiler::Attr*>> out;

    for (const xnote::profiler::Attr& attr: entity.attrs) {
        std::vector<std::vector<const xnote::profiler::Attr*>>::iterator group = std::find_if(out.begin(), out.end(), [&attr](const std::vector<const xnote::profiler::Attr*>& values) {
            return values.front()->key == attr.key;
        });

        if (group == out.end()) group = out.insert(out.end(), std::vector<const xnote::profiler::Attr*>());
        group->insert(group->begin(), &attr); // the later of two values of one date comes first
    }
    for (std::vector<const xnote::profiler::Attr*>& values: out)
        std::stable_sort(values.begin(), values.end(), [](const xnote::profiler::Attr* a, const xnote::profiler::Attr* b) {return a->date > b->date;});
    return out;
}

std::string xnote::profiler::Dossier::lowest(const xnote::profiler::Entity& entity) const
{
    std::string out = "verified";
    const std::vector<std::vector<const xnote::profiler::Attr*>> all = fields(entity);

    if (all.empty()) return "probable";
    for (const std::vector<const xnote::profiler::Attr*>& values: all)
        if (rank_of(this->reliability(values.front()->source)) < rank_of(out)) out = this->reliability(values.front()->source);
    return out;
}
