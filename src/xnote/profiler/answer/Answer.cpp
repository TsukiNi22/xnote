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
##  @file Answer.cpp

File Description:
##  Ready answers and the one-page sheet
\**************************************************************/

#include "xnote/profiler/answer/Answer.hpp"
#include "xnote/profiler/date/Date.hpp"
#include "xnote/core/json/Doc.hpp"
#include "xnote/search/Text.hpp"
#include <initializer_list>
#include <algorithm>
#include <optional>
#include <array>
#include <set>

using xnote::profiler::Dossier;
using xnote::profiler::Entity;
using xnote::profiler::Attr;
using xnote::json::Doc;

namespace {

// ---------- what is asked -------- //

struct Kind {
    std::string_view id;
    std::string_view words; // folded, one space apart
};

constexpr std::array<Kind, 12> KINDS = {{
    {"birth", "birth born birthday naissance ne nee anniversaire dob"},
    {"address", "address adresse residence reside live lives home habite domicile where location lieu"},
    {"phone", "phone telephone tel mobile number numero portable gsm call appel"},
    {"email", "email mail courriel"},
    {"employer", "employer employeur company societe entreprise works work travaille boss organisation organization"},
    {"job", "job poste role title fonction metier position profession occupation"},
    {"accounts", "account accounts compte comptes username pseudo handle social forum login"},
    {"contacts", "contact contacts knows connait associates associes relations friends amis colleague colleagues collegues"},
    {"web", "domain domains domaine site web ip host server"},
    {"last", "last dernier derniere recent latest event evenement seen vu"},
    {"age", "age ans years old"},
    {"generic", ""},
}};

// Equal, or one is the start of the other: a short prefix of the word, or the word with 2 letters more
bool token_matches(const std::string_view token, const std::string_view word)
{
    if (token == word) return true;
    if (token.size() >= 3 && word.starts_with(token)) return true;
    return word.size() >= 3 && token.starts_with(word) && token.size() - word.size() <= 2;
}

// ---------- JSON -------- //

class Writer {
    private:
        Doc _doc;

    public:
        yyjson_mut_val* object(void)     {return yyjson_mut_obj(this->_doc.get());};
        yyjson_mut_val* root(void) const {return this->_doc.root();};
        std::string write(void) const    {return this->_doc.write();};

        yyjson_mut_val* text(const std::string_view value)                                         {return yyjson_mut_strncpy(this->_doc.get(), value.data(), value.size());};
        void set(yyjson_mut_val* object, const std::string_view key, yyjson_mut_val* value)        {Doc::set(this->_doc.get(), object, key, value);};
        void set(yyjson_mut_val* object, const std::string_view key, const std::string_view value) {this->set(object, key, this->text(value));};
        yyjson_mut_val* list(yyjson_mut_val* object, const std::string_view key)
        {
            yyjson_mut_val* out = yyjson_mut_arr(this->_doc.get());

            this->set(object, key, out);
            return out;
        };
        // a JSON text of the base (a title), written as a value
        void raw(yyjson_mut_val* object, const std::string_view key, const std::string& json)
        {
            const std::optional<Doc> wrapped = Doc::parse("{\"v\":" + json + "}");

            this->set(object, key, wrapped ? yyjson_mut_val_mut_copy(this->_doc.get(), Doc::member(wrapped->root(), "v")) : yyjson_mut_null(this->_doc.get()));
        };

        Writer(): _doc{*Doc::parse("{}")} { /* Nothing */ };
};

// ---------- answers -------- //

struct Line {
    std::string value;
    std::string key;
    std::string since;
    std::string source;
    std::string note;
};

// The current value of each of these attributes
void attr_lines(const Entity& entity, const std::initializer_list<std::string_view> keys, std::vector<Line>& out)
{
    for (const std::vector<const Attr*>& values: Dossier::fields(entity)) {
        const Attr& now = *values.front();

        if (std::find(keys.begin(), keys.end(), now.key) == keys.end()) continue;
        out.push_back({now.value, now.key, now.date, now.source, values.size() > 1 ? values[1]->value : std::string()});
    }
}

// The entities linked by a relation of one of these types (empty: any), in the direction asked, newest first
void linked_lines(const Dossier& dossier, const Entity& entity, const std::initializer_list<std::string_view> types, const bool out_going, const bool in_coming, const std::initializer_list<std::string_view> kinds, std::vector<Line>& out)
{
    const std::size_t first = out.size();

    for (const xnote::profiler::Relation& relation: dossier.relations()) {
        const bool from = out_going && relation.from == entity.id;
        const bool to = in_coming && relation.to == entity.id;

        if ((!from && !to) || (types.size() != 0 && std::find(types.begin(), types.end(), relation.type) == types.end())) continue;
        const Entity* other = dossier.entity(from ? relation.to : relation.from);

        if (other == nullptr || (kinds.size() != 0 && std::find(kinds.begin(), kinds.end(), other->type) == kinds.end())) continue;
        out.push_back({other->name, relation.type, relation.since, relation.source, {}});
    }
    std::stable_sort(out.begin() + static_cast<std::ptrdiff_t>(first), out.end(), [](const Line& a, const Line& b) {return a.since > b.since;});
}

void last_event(const Dossier& dossier, const Entity& entity, const std::string_view today, std::vector<Line>& out)
{
    for (std::vector<xnote::profiler::Event>::const_reverse_iterator event = dossier.events().rbegin(); event != dossier.events().rend(); ++event) {
        if (event->date > today || std::find(event->entities.begin(), event->entities.end(), entity.id) == event->entities.end()) continue;
        out.push_back({event->title, "event", event->date, event->source, event->kind});
        return;
    }
}

void generic_lines(const Entity& entity, const std::vector<std::string>& tokens, std::vector<Line>& out)
{
    for (const std::vector<const Attr*>& values: Dossier::fields(entity)) {
        const Attr& now = *values.front();
        const std::string text = xnote::search::Text::fold(now.key + " " + now.value);

        if (std::any_of(tokens.begin(), tokens.end(), [&text](const std::string& token) {return token.size() >= 3 && text.find(token) != std::string::npos;}))
            out.push_back({now.value, now.key, now.date, now.source, {}});
    }
}

std::vector<Line> lines_of(const Dossier& dossier, const Entity& entity, const std::string_view kind, const std::string_view question, const std::string_view today)
{
    std::vector<Line> out;

    if (kind == "birth" && !entity.born.empty()) out.push_back({entity.born, "born", {}, entity.bornSource, {}});
    if (kind == "age") {
        const std::optional<int> age = xnote::profiler::date::ageAt(entity.born, today);

        if (age) out.push_back({std::to_string(*age), "age", {}, entity.bornSource, entity.born});
    }
    if (kind == "address") {
        attr_lines(entity, {"residence", "address"}, out);
        for (const xnote::profiler::Relation& relation: dossier.relations()) {
            const Entity* place = relation.from == entity.id && relation.type == "lives_in" ? dossier.entity(relation.to) : nullptr;

            if (place == nullptr) continue;
            const std::size_t first = out.size();

            attr_lines(*place, {"address"}, out);
            if (out.size() == first) out.push_back({place->name, "lives_in", relation.since, relation.source, {}});
        }
    }
    if (kind == "phone" || kind == "email") {
        attr_lines(entity, {kind}, out);
        linked_lines(dossier, entity, {"uses"}, true, false, {kind}, out);
    }
    if (kind == "employer") {
        linked_lines(dossier, entity, {"works_for", "contractor_of", "director_of", "client_of"}, true, false, {"org"}, out);
        if (entity.type == "org") linked_lines(dossier, entity, {"owns", "director_of"}, false, true, {}, out);
    }
    if (kind == "job") attr_lines(entity, {"job"}, out);
    if (kind == "accounts") linked_lines(dossier, entity, {"uses"}, true, false, {"account"}, out);
    if (kind == "contacts") linked_lines(dossier, entity, {}, true, true, {"person"}, out);
    if (kind == "web") {
        linked_lines(dossier, entity, {}, true, true, {"domain", "ip"}, out);
        if (entity.type == "domain") linked_lines(dossier, entity, {"resolves_to"}, true, false, {"ip"}, out);
    }
    if (kind == "last") last_event(dossier, entity, today, out);
    if (kind == "generic") generic_lines(entity, xnote::search::Text::tokens(question), out);
    return out;
}

// ---------- sheet -------- //

void sheet_fields(Writer& writer, const Dossier& dossier, const Entity& entity)
{
    yyjson_mut_val* fields = writer.list(writer.root(), "fields");

    for (const std::vector<const Attr*>& values: Dossier::fields(entity)) {
        yyjson_mut_val* field = writer.object();

        writer.set(field, "key", values.front()->key);
        yyjson_mut_val* list = writer.list(field, "values");

        for (const Attr* attr: values) {
            yyjson_mut_val* item = writer.object();

            writer.set(item, "value", attr->value);
            writer.set(item, "date", attr->date);
            writer.set(item, "author", attr->author);
            writer.set(item, "source", attr->source);
            writer.set(item, "reliability", dossier.reliability(attr->source));
            yyjson_mut_arr_append(list, item);
        }
        yyjson_mut_arr_append(fields, field);
    }
}

void sheet_links(Writer& writer, const Dossier& dossier, const Entity& entity, std::set<std::string>& sources)
{
    yyjson_mut_val* relations = writer.list(writer.root(), "relations");
    yyjson_mut_val* events = writer.list(writer.root(), "events");

    for (const xnote::profiler::Relation& relation: dossier.relations()) {
        const bool out = relation.from == entity.id;

        if (!out && relation.to != entity.id) continue;
        const Entity* other = dossier.entity(out ? relation.to : relation.from);

        if (other == nullptr) continue;
        yyjson_mut_val* item = writer.object();
        yyjson_mut_val* end = writer.object();

        writer.set(item, "id", relation.id);
        writer.set(item, "type", relation.type);
        writer.set(item, "direction", out ? "out" : "in");
        writer.set(end, "id", other->id);
        writer.set(end, "name", other->name);
        writer.set(end, "type", other->type);
        writer.set(item, "other", end);
        writer.set(item, "since", relation.since);
        writer.set(item, "source", relation.source);
        sources.insert(relation.source);
        yyjson_mut_arr_append(relations, item);
    }
    for (const xnote::profiler::Event& event: dossier.events()) {
        if (std::find(event.entities.begin(), event.entities.end(), entity.id) == event.entities.end()) continue;
        yyjson_mut_val* item = writer.object();
        const std::optional<int> age = xnote::profiler::date::ageAt(entity.born, event.date);

        writer.set(item, "id", event.id);
        writer.set(item, "date", event.date);
        writer.set(item, "time", event.time);
        writer.set(item, "kind", event.kind);
        writer.raw(item, "title", event.title);
        writer.set(item, "source", event.source);
        if (age) writer.raw(item, "age", std::to_string(*age));
        sources.insert(event.source);
        yyjson_mut_arr_append(events, item);
    }
}

}

std::string xnote::profiler::questionKind(const std::string_view question)
{
    const std::vector<std::string> tokens = xnote::search::Text::tokens(question);
    const std::string folded = xnote::search::Text::fold(question);

    if (folded.find("date de naissance") != std::string::npos) return "birth";
    if (folded.find("how old") != std::string::npos || folded.find("quel age") != std::string::npos) return "age";
    for (const Kind& kind: KINDS)
        for (const std::string& word: xnote::search::Text::tokens(kind.words))
            if (std::any_of(tokens.begin(), tokens.end(), [&word](const std::string& token) {return token_matches(token, word);})) return std::string(kind.id);
    return "generic";
}

std::string xnote::profiler::answer(const Dossier& dossier, const Entity& entity, const std::string_view question, const std::string_view today)
{
    Writer writer;
    const std::string kind = questionKind(question);

    writer.set(writer.root(), "entity", entity.id);
    writer.set(writer.root(), "kind", kind);
    yyjson_mut_val* answers = writer.list(writer.root(), "answers");

    for (const Line& line: lines_of(dossier, entity, kind, question, today)) {
        yyjson_mut_val* item = writer.object();

        if (line.key == "event") writer.raw(item, "value", line.value);
        else writer.set(item, "value", line.value);
        writer.set(item, "key", line.key);
        writer.set(item, "since", line.since);
        writer.set(item, "source", line.source);
        writer.set(item, "reliability", dossier.reliability(line.source));
        writer.set(item, "note", line.note);
        yyjson_mut_arr_append(answers, item);
    }
    return writer.write();
}

std::string xnote::profiler::sheet(const Dossier& dossier, const Entity& entity, const std::string_view today)
{
    Writer writer;
    std::set<std::string> sources = {entity.bornSource};
    const std::optional<int> age = xnote::profiler::date::ageAt(entity.born, today);
    const Attr* last = nullptr;
    yyjson_mut_val* root = writer.root();

    writer.set(root, "id", entity.id);
    writer.set(root, "type", entity.type);
    writer.set(root, "name", entity.name);
    writer.set(root, "born", entity.born);
    if (age) writer.raw(root, "age", std::to_string(*age));
    writer.set(root, "reliability", dossier.lowest(entity));
    yyjson_mut_val* aliases = writer.list(root, "aliases");
    yyjson_mut_val* tags = writer.list(root, "tags");

    for (const std::string& alias: entity.aliases)
        yyjson_mut_arr_append(aliases, writer.text(alias));
    for (const std::string& tag: entity.tags)
        yyjson_mut_arr_append(tags, writer.text(tag));
    for (const Attr& attr: entity.attrs) {
        sources.insert(attr.source);
        if (last == nullptr || attr.date >= last->date) last = &attr;
    }
    if (last != nullptr) {
        yyjson_mut_val* change = writer.object();

        writer.set(change, "key", last->key);
        writer.set(change, "date", last->date);
        writer.set(change, "author", last->author);
        writer.set(root, "lastChange", change);
    }
    sheet_fields(writer, dossier, entity);
    sheet_links(writer, dossier, entity, sources);
    yyjson_mut_val* list = writer.list(root, "sources");

    for (const std::string& id: sources) {
        const xnote::profiler::Source* source = dossier.source(id);

        if (source == nullptr) continue;
        yyjson_mut_val* item = writer.object();

        writer.set(item, "id", source->id);
        writer.raw(item, "title", source->title);
        writer.set(item, "reliability", dossier.reliability(source->id));
        yyjson_mut_arr_append(list, item);
    }
    return writer.write();
}
