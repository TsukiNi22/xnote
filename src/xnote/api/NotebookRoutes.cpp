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
##  @file NotebookRoutes.cpp

File Description:
##  Notebook routes beyond the generic CRUD: calendar range, task and journal filters, template use, backlinks, content settings
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/ContentSettings.hpp"
#include "xnote/notebook/NotebookType.hpp"
#include "xnote/storage/StorageType.hpp"
#include "xnote/notebook/Templates.hpp"
#include "xnote/notebook/Notebook.hpp"
#include "xnote/notebook/IRecords.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/api/IRecordStore.hpp"
#include "xnote/notebook/Agenda.hpp"
#include "xnote/notebook/Check.hpp"
#include "xnote/api/Errors.hpp"
#include "xnote/api/Json.hpp"
#include "xnote/api/Wire.hpp"
#include "xnote/api/Api.hpp"
#include <optional>
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

#define XNOTE_AUTHOR_MAX 128 // bytes of an author name

/* ------------------------------- helpers ------------------------------- */

namespace {

using xnote::api::Json;
using xnote::server::Request;
using xnote::server::Response;

[[noreturn]] void bad_request(const std::string& info)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, info);
}

std::string query_of(const Request& request, const std::string& key)
{
    const auto it = request.query.find(key);

    return it == request.query.end() ? std::string() : it->second;
}

std::vector<std::string> split(const std::string& text)
{
    std::vector<std::string> out;
    std::size_t from = 0;

    while (from <= text.size()) {
        std::size_t to = text.find(',', from);

        if (to == std::string::npos) to = text.size();
        if (to > from) out.push_back(text.substr(from, to - from));
        from = to + 1;
    }
    if (out.size() > 64) bad_request("too many values");
    return out;
}

std::uint64_t parse_number(const std::string& text, const char* what)
{
    std::uint64_t value = 0;

    if (text.empty() || text.size() > 18) bad_request(std::string("invalid ") + what);
    for (const char c: text) {
        if (c < '0' || c > '9') bad_request(std::string("invalid ") + what);
        value = value * 10 + static_cast<std::uint64_t>(c - '0');
    }
    return value;
}

std::optional<std::uint64_t> if_match(const Request& request)
{
    const auto it = request.headers.find("if-match");
    std::string text;

    if (it == request.headers.end()) return std::nullopt;
    text = it->second;
    if (text.size() >= 2 && text.front() == '"' && text.back() == '"') text = text.substr(1, text.size() - 2);
    return parse_number(text, "If-Match");
}

xnote::storage::Author author_of(const Json& body)
{
    xnote::storage::Author author;

    if (body.has("author")) {
        const std::optional<std::string> name = body.getString("author");

        if (!name) bad_request("author must be a string");
        if (name->size() > XNOTE_AUTHOR_MAX) bad_request("author is too long");
        if (!name->empty()) author.name = *name;
    }
    return author;
}

// A string member of the body: missing = empty, another type = 400
std::string text_of(const Json& body, const char* key)
{
    if (!body.has(key)) return {};
    const std::optional<std::string> value = body.getString(key);

    if (!value) {
        if (body.getRaw(key) == std::optional<std::string>("null")) return {};
        bad_request(std::string(key) + " must be a string");
    }
    return *value;
}

Json body_of(const Request& request)
{
    Json body = Json::parse(request.body);

    if (!body.isObject()) bad_request("the body must be a JSON object");
    return body;
}

// The IRecords the Notebook services read and write through: the store of the base (the writes are validated and linked by it)
class StoreRecords final: public xnote::notebook::IRecords {
    private:
        xnote::api::IRecordStore& _store;

    public:
        xnote::storage::Record create(const std::string& kind, const std::string& data, const xnote::storage::Author& author, const std::string& id) override                                                       {return this->_store.create(kind, id, data, author);};
        std::optional<xnote::storage::Record> get(const std::string& kind, const std::string& id) const override                     {return this->_store.get(kind, id);};
        xnote::storage::Page list(const xnote::storage::Query& query) const override                                                 {return this->_store.list(query);};
        xnote::storage::Record update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op) override {return this->_store.update(kind, id, data, rev, author, op);};
        xnote::storage::Record remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author) override                                                       {return this->_store.remove(kind, id, rev, author);};
        void setEdges(const xnote::storage::Ref& from, const std::string& kind, const std::vector<xnote::storage::Ref>& to) override {(void)from; (void)kind; (void)to;}; // the store of a base keeps its edges itself
        std::vector<xnote::storage::Edge> getBacklinks(const xnote::storage::Ref& to) const override                                 {return this->_store.getBacklinks(to);};
        std::vector<xnote::storage::Edge> getEdges(const xnote::storage::Ref& from) const override                                   {(void)from; return {};};

        StoreRecords& operator=(const StoreRecords& other) = delete;
        StoreRecords(const StoreRecords& other) = delete;
        explicit StoreRecords(xnote::api::IRecordStore& store): _store{store} { /* Nothing */ };
};

// The stored content settings (empty = none yet) and the revision
std::string stored_content(const xnote::api::IRecordStore& store, std::uint64_t& rev)
{
    const std::optional<xnote::storage::Record> record = store.get(xnote::notebook::ContentSettings::kind, xnote::notebook::ContentSettings::id);

    rev = record.has_value() && !record->deleted ? record->rev : 0;
    return rev == 0 ? std::string() : record->data;
}

std::string default_lang(const xnote::api::IRecordStore& store)
{
    std::uint64_t rev = 0;

    return xnote::notebook::ContentSettings::authorLang(stored_content(store, rev));
}

// A sorted list as a page: offset cursor, `total` counts every match
Response paged(const xnote::notebook::Found& found, const Request& request)
{
    const std::string limitText = query_of(request, "limit");
    std::size_t limit = limitText.empty() ? 100 : static_cast<std::size_t>(parse_number(limitText, "limit"));
    const std::string cursorText = query_of(request, "cursor");
    const std::size_t from = cursorText.empty() ? 0 : static_cast<std::size_t>(parse_number(cursorText, "cursor"));
    std::vector<std::string> fields;
    std::string out = "{\"data\":[";
    std::size_t end = 0;
    Response response;

    if (limit == 0 || limit > 1000) limit = 1000;
    for (const std::string& name: split(query_of(request, "fields"))) fields.push_back(name);
    end = std::min(found.records.size(), from + limit);
    for (std::size_t i = from; i < end; ++i) out += (i > from ? "," : "") + xnote::api::Wire::record(found.records[i], fields);
    out += "],\"rev\":" + std::to_string(found.rev) + ",\"next\":" + (end < found.records.size() ? "\"" + std::to_string(end) + "\"" : std::string("null")) + ",\"total\":" + std::to_string(found.records.size()) + "}";
    response.body = out;
    return response;
}

std::string records_json(const std::vector<xnote::storage::Record>& records, const std::vector<std::string>& fields)
{
    std::string out = "[";

    for (std::size_t i = 0; i < records.size(); ++i) out += (i > 0 ? "," : "") + xnote::api::Wire::record(records[i], fields);
    return out + "]";
}

Response conflict_at(const xnote::api::IRecordStore& store, const std::string& kind, const std::string& id, const utils::exception::IException& e)
{
    xnote::api::Failure failure = xnote::api::Errors::describe(e);
    const std::optional<xnote::storage::Record> current = store.get(kind, id);

    if (current && !current->deleted) failure.info = "{\"rev\":" + std::to_string(current->rev) + "}";
    return xnote::api::Errors::response(failure);
}

bool is_conflict(const utils::exception::IException& e)
{
    return e.getCode() == static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::StorageConflict);
}

// The records of a plain `kind` list, called as the generic route does (the route has no {kind} part)
Request as_kind(const Request& request, const char* kind)
{
    Request copy = request;

    copy.params["kind"] = kind;
    return copy;
}

} // namespace

/* ------------------------------- routes ------------------------------- */

Response xnote::api::Api::getCalendar_(const Request& request) const
{
    if (!request.query.contains("from") && !request.query.contains("to") && !request.query.contains("show")) return this->listRecords_(as_kind(request, "calendar"));
    const xnote::api::Api::Entry entry = this->resolve_(request, false);
    const std::string from = query_of(request, "from");
    const std::string to = query_of(request, "to");
    const std::vector<std::string> show = query_of(request, "show").empty() ? std::vector<std::string>{"events", "tasks", "journal"} : split(query_of(request, "show"));
    bool events = false;
    bool tasks = false;
    bool journal = false;
    Response response;

    if (from.empty() || to.empty()) bad_request("from and to are both needed");
    if (!xnote::notebook::Check::isDate(from) || !xnote::notebook::Check::isDate(to) || to < from) bad_request("from and to must be dates, to not before from");
    for (const std::string& name: show) {
        if (name == "events") events = true;
        else if (name == "tasks") tasks = true;
        else if (name == "journal") journal = true;
        else bad_request("show: events, tasks or journal");
    }
    StoreRecords records(*entry.store);
    const xnote::notebook::Range range = xnote::notebook::Agenda::range(records, from, to, events, tasks, journal);
    std::vector<std::string> fields = split(query_of(request, "fields"));
    const std::vector<std::string> lean = {"date", "mood", "tags", "tasks", "events"};

    response.body = Json::data("{\"from\":" + Json::escape(from) + ",\"to\":" + Json::escape(to) + ",\"events\":" + records_json(range.events, fields) + ",\"tasks\":" + records_json(range.tasks, fields)
        + ",\"journal\":" + records_json(range.journal, lean) + ",\"truncated\":" + (range.truncated ? "true" : "false") + "}", range.rev);
    return response;
}

Response xnote::api::Api::getTasks_(const Request& request) const
{
    static const char* const names[] = {"state", "tag", "page", "from", "to", "today", "sort"};
    bool filtered = false;

    for (const char* name: names) filtered = filtered || request.query.contains(name);
    if (!filtered) return this->listRecords_(as_kind(request, "tasks"));
    const xnote::api::Api::Entry entry = this->resolve_(request, false);
    xnote::notebook::TaskQuery query;

    query.states = split(query_of(request, "state"));
    query.tag = query_of(request, "tag");
    query.page = query_of(request, "page");
    query.from = query_of(request, "from");
    query.to = query_of(request, "to");
    query.today = query_of(request, "today");
    if (request.query.contains("sort")) query.sort = query_of(request, "sort");
    StoreRecords records(*entry.store);

    try {
        return paged(xnote::notebook::Agenda::tasks(records, query), request);
    } catch (const utils::exception::IException& e) {
        if (e.getCode() == static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::NotebookInvalid)) bad_request(e.what());
        throw;
    }
}

Response xnote::api::Api::getJournal_(const Request& request) const
{
    static const char* const names[] = {"from", "to", "tag", "mood", "order"};
    bool filtered = false;

    for (const char* name: names) filtered = filtered || request.query.contains(name);
    if (!filtered) return this->listRecords_(as_kind(request, "journal"));
    const xnote::api::Api::Entry entry = this->resolve_(request, false);
    xnote::notebook::JournalQuery query;
    const std::string order = query_of(request, "order");

    query.from = query_of(request, "from");
    query.to = query_of(request, "to");
    query.tag = query_of(request, "tag");
    if (request.query.contains("mood")) query.mood = static_cast<int>(parse_number(query_of(request, "mood"), "mood"));
    if (!order.empty() && order != "asc" && order != "desc") bad_request("order: asc or desc");
    query.ascending = order == "asc";
    StoreRecords records(*entry.store);

    try {
        return paged(xnote::notebook::Agenda::journal(records, query), request);
    } catch (const utils::exception::IException& e) {
        if (e.getCode() == static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::NotebookInvalid)) bad_request(e.what());
        throw;
    }
}

Response xnote::api::Api::useTemplate_(const Request& request) const
{
    const Json body = body_of(request);
    const bool dry = body.getRaw("dryRun") == std::optional<std::string>("true");
    const xnote::api::Api::Entry entry = this->resolve_(request, !dry);
    const std::string id = request.params.at("id");
    xnote::notebook::UseRequest use;
    const std::optional<std::uint64_t> rev = if_match(request);
    Response response;

    use.author = author_of(body);
    use.into = text_of(body, "into");
    use.title = text_of(body, "title");
    use.date = text_of(body, "date");
    use.time = text_of(body, "time");
    use.lang = text_of(body, "lang");
    use.id = text_of(body, "id");
    use.today = text_of(body, "today");
    use.dryRun = dry;
    use.append = rev.has_value();
    use.rev = rev.value_or(0);
    use.defaultLang = default_lang(*entry.store);
    if (body.has("data")) {
        if (!body.isObject("data")) bad_request("data must be an object");
        use.data = *body.getRaw("data");
    }
    StoreRecords records(*entry.store);

    try {
        const xnote::notebook::Used used = xnote::notebook::Templates::use(records, id, use);

        if (used.dry) {
            response.body = Json::data("{\"kind\":" + Json::escape(used.kind) + ",\"id\":" + (used.kind == "journal" ? Json::escape(use.date.empty() ? xnote::notebook::Check::today() : use.date) : std::string("null")) + ",\"data\":" + used.data + "}", 0);
            return response;
        }
        response.status = used.created ? 201 : 200;
        response.body = Json::data(xnote::api::Wire::record(used.record), used.record.rev);
        return response;
    } catch (const utils::exception::IException& e) {
        if (is_conflict(e) && use.into != "pages") return conflict_at(*entry.store, "journal", use.date.empty() ? xnote::notebook::Check::today() : use.date, e);
        throw;
    }
}

Response xnote::api::Api::getBacklinks_(const Request& request) const
{
    const xnote::api::Api::Entry entry = this->resolve_(request, false);
    const std::string kind = request.params.at("kind");
    const std::string id = request.params.at("id");
    Response response;

    if (!xnote::notebook::Notebook::isKind(kind)) throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookUnknownKind, kind.substr(0, 32));
    StoreRecords records(*entry.store);
    xnote::notebook::Notebook notebook(records);
    std::string out = "[";
    bool first = true;

    for (const xnote::notebook::Backlink& link: notebook.backlinks(kind, id)) {
        out += std::string(first ? "" : ",") + "{\"kind\":" + Json::escape(link.kind) + ",\"id\":" + Json::escape(link.id) + ",\"edge\":" + Json::escape(link.edge) + ",\"title\":" + Json::escape(link.title)
            + ",\"date\":" + (link.date.empty() ? std::string("null") : Json::escape(link.date)) + "}";
        first = false;
    }
    response.body = Json::data(out + "]", entry.store->list(xnote::storage::Query{.kind = "settings", .limit = 1}).rev);
    return response;
}

Response xnote::api::Api::getContent_(const Request& request) const
{
    const xnote::api::Api::Entry entry = this->resolve_(request, false);
    std::uint64_t rev = 0;
    const std::string stored = stored_content(*entry.store, rev);
    StoreRecords records(*entry.store);
    Response response;

    response.body = Json::data(xnote::notebook::ContentSettings::view(stored, xnote::notebook::ContentSettings::knownNames(records, stored)), rev);
    return response;
}

Response xnote::api::Api::putContent_(const Request& request) const
{
    const xnote::api::Api::Entry entry = this->resolve_(request, true);
    const std::optional<std::uint64_t> rev = if_match(request);
    const Json body = body_of(request);
    std::uint64_t current = 0;
    Response response;

    if (!rev) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiPreconditionRequired);
    if (!body.isObject("data")) bad_request("data is required");
    const std::string stored = stored_content(*entry.store, current);
    const std::string merged = xnote::notebook::ContentSettings::merge(stored, *body.getRaw("data"));
    xnote::storage::Record record;

    try {
        if (*rev != current) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageConflict);
        if (current == 0) record = entry.store->create(xnote::notebook::ContentSettings::kind, xnote::notebook::ContentSettings::id, merged, author_of(body));
        else record = entry.store->update(xnote::notebook::ContentSettings::kind, xnote::notebook::ContentSettings::id, merged, current, author_of(body));
    } catch (const utils::exception::IException& e) {
        if (!is_conflict(e)) throw;
        xnote::api::Failure failure = xnote::api::Errors::describe(e);

        failure.info = "{\"rev\":" + std::to_string(current) + "}";
        return xnote::api::Errors::response(failure);
    }
    StoreRecords records(*entry.store);

    response.body = Json::data(xnote::notebook::ContentSettings::view(record.data, xnote::notebook::ContentSettings::knownNames(records, record.data)), record.rev);
    return response;
}
