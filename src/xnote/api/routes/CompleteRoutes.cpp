/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 07/12/2026 by @author Tsukini

File Name:
##  @file CompleteRoutes.cpp

File Description:
##  Completion, related items, classification, palette recents and cross-base search routes
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/search/complete/CompleteType.hpp"
#include "xnote/api/routes/CompleteRoutes.hpp"
#include "xnote/search/complete/Complete.hpp"
#include "xnote/search/complete/Similar.hpp"
#include "xnote/api/routes/SearchRoutes.hpp"
#include "xnote/api/routes/HistoryTools.hpp"
#include "xnote/search/complete/Merge.hpp"
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/vault/entry/Entry.hpp"
#include "xnote/api/IWorkerAccess.hpp"
#include "xnote/search/SearchType.hpp"
#include "xnote/api/wire/Errors.hpp"
#include "xnote/search/Engine.hpp"
#include "xnote/api/wire/Wire.hpp"
#include "xnote/api/wire/Json.hpp"
#include "xnote/search/Match.hpp"
#include <functional>
#include <exception>
#include <yyjson.h>
#include <optional>
#include <charconv>
#include <cstdint>
#include <cstddef>
#include <utility>
#include <future>
#include <chrono>
#include <string>
#include <vector>
#include <cmath>
#include <tuple>

#define XNOTE_ALL_LIMIT_DEFAULT 20
#define XNOTE_ALL_LIMIT_MAX 50
#define XNOTE_RELATED_LIMIT_DEFAULT 5
#define XNOTE_KINDS_MAX 16
#define XNOTE_WORKER_WAIT 15 // s

/* ------------------------------- helpers ------------------------------- */

namespace {

using xnote::api::HistoryTools;
using xnote::api::Json;
using xnote::search::complete::Item;

// limit: default when missing, `max` for 0 or more than `max`
std::size_t limit_of(const xnote::server::Request& request, const std::size_t fallback, const std::size_t max)
{
    const std::string text = HistoryTools::query(request, "limit");
    const std::uint64_t value = text.empty() ? fallback : HistoryTools::number(text, "limit");

    return value == 0 || value > max ? max : static_cast<std::size_t>(value);
}

std::vector<std::string> kinds_of(const xnote::server::Request& request)
{
    const std::vector<std::string> kinds = HistoryTools::csv(HistoryTools::query(request, "kinds"), XNOTE_KINDS_MAX, "kinds");

    for (const std::string& kind: kinds)
        HistoryTools::checkKind(kind);
    return kinds;
}

std::string lang_of(const xnote::server::Request& request)
{
    const std::string lang = HistoryTools::query(request, "lang");
    bool valid = lang.size() >= 2 && lang.size() <= 3;

    if (lang.empty()) return lang;
    for (const char c: lang)
        valid = valid && c >= 'a' && c <= 'z';
    if (!valid) HistoryTools::badRequest("lang: 2 or 3 lower case letters");
    return lang;
}

std::string strings_json(const std::vector<std::string>& values)
{
    std::string out = "[";

    for (std::size_t i = 0; i < values.size(); ++i)
        out += (i == 0 ? "" : ",") + Json::escape(values[i]);
    return out + "]";
}

std::string optional_text(const std::string& text)
{
    return text.empty() ? std::string("null") : Json::escape(text);
}

std::string item_json(const Item& item)
{
    std::string out = "{\"text\":" + Json::escape(item.text) + ",\"count\":" + (item.count ? std::to_string(*item.count) : std::string("null")) + ",\"ranges\":[";

    for (std::size_t i = 0; i < item.ranges.size(); ++i)
        out += std::string(i == 0 ? "" : ",") + "[" + std::to_string(item.ranges[i].start) + "," + std::to_string(item.ranges[i].end) + "]";
    return out + "],\"kind\":" + optional_text(item.kind) + ",\"id\":" + optional_text(item.id) + ",\"tier\":" + (item.tier ? Json::escape(xnote::search::Match::tierName(*item.tier)) : std::string("null")) + "}";
}

xnote::storage::BaseWorker* worker_of(xnote::api::IRecordStore* store)
{
    xnote::api::IWorkerAccess* access = dynamic_cast<xnote::api::IWorkerAccess*>(store);

    if (access == nullptr) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerNotFound);
    return &access->getWorker();
}

// An Open base (level 0, not sealed) may show in a default browser window: it never sees a sensitive base
bool sensitive(const xnote::api::BaseInfo& info)
{
    return info.kind == "sealed" || info.level > 0;
}

// The reason a base of a cross-base search gave no answer
std::string failure_reason(const std::exception_ptr& error)
{
    try {
        std::rethrow_exception(error);
    } catch (const utils::exception::IException& e) {
        if (e.getCode() == static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::SearchIndexDamaged)) return "damaged";
        if (e.getCode() == static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::SearchInvalidQuery)) throw; // the query itself: the same for every base
        return "closed";
    } catch (...) {
        return "closed";
    }
}

// A base of a cross-base search, and its answer on the way
struct Asked {
    xnote::api::BaseInfo info;
    xnote::storage::BaseWorker* worker = nullptr;
    std::future<xnote::search::Results> answer;
};

// What the bases that answered gave
struct Gathered {
    std::vector<xnote::search::complete::BaseAnswer> answers;
    std::string bases = "["; // one object per base that answered, not closed
    std::string queryJson; // the query as the first answer read it (no answer: empty)
    std::size_t total = 0;
};

// The base of the window: known, not refused, unlocked
const xnote::api::Api::Listed& origin_of(const std::vector<xnote::api::Api::Listed>& listed, const std::string& from)
{
    const xnote::api::Api::Listed* origin = nullptr;

    for (const xnote::api::Api::Listed& base: listed)
        if (base.info.id == from) origin = &base;
    if (origin == nullptr || origin->info.refused) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBaseNotFound);
    if (origin->store == nullptr) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBaseLocked);
    return *origin;
}

// One more object of the `skipped` list
void skip_base(std::string& skipped, const xnote::api::BaseInfo& info, const std::string& reason)
{
    skipped += (skipped.size() > 1 ? "," : "") + std::string("{\"base\":") + Json::escape(info.id) + ",\"alias\":" + Json::escape(info.alias.empty() ? info.id : info.alias) + ",\"reason\":" + Json::escape(reason) + "}";
}

// The scope is `origin` first, then the order of GET /bases; every unlocked base of it is asked, the locked ones are skipped
std::vector<Asked> ask_bases(const std::vector<xnote::api::Api::Listed>& listed, const xnote::api::Api::Listed& origin, const xnote::search::Query& query, std::string& skipped)
{
    std::vector<const xnote::api::Api::Listed*> scope = {&origin};
    std::vector<Asked> asked;

    for (const xnote::api::Api::Listed& base: listed)
        if (&base != &origin && !base.info.refused && (sensitive(origin.info) || !sensitive(base.info))) scope.push_back(&base);
    for (const xnote::api::Api::Listed* base: scope) {
        if (base->store == nullptr) {
            skip_base(skipped, base->info, "locked");
            continue;
        }
        Asked one;

        one.info = base->info;
        one.worker = worker_of(base->store);
        one.answer = one.worker->submit([worker = one.worker, query](xnote::storage::Repository& repository) {
            xnote::search::Query mine = query;

            if (mine.lang.empty()) mine.lang = xnote::api::SearchRoutes::baseLang(repository);
            return xnote::search::Engine(worker->getBase()).search(mine);
        });
        asked.push_back(std::move(one));
    }
    return asked;
}

// The answers, one deadline for all of them; a base without one is skipped with the reason
Gathered gather(std::vector<Asked>& asked, std::string& skipped)
{
    const std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::now() + std::chrono::seconds(XNOTE_WORKER_WAIT);
    Gathered gathered;

    for (Asked& one: asked) {
        std::string reason;

        if (one.answer.wait_until(deadline) != std::future_status::ready) reason = "timeout";
        else {
            try {
                const xnote::search::Results results = one.answer.get();
                xnote::search::complete::BaseAnswer answer;

                if (gathered.queryJson.empty()) gathered.queryJson = xnote::api::SearchRoutes::queryJson(results);
                answer.base = one.info.id;
                answer.results = results.results;
                answer.total = results.total;
                answer.approx = results.approx;
                answer.index = results.index;
                gathered.total += results.total;
                gathered.bases += (gathered.bases.size() > 1 ? "," : "") + std::string("{\"base\":") + Json::escape(answer.base) + ",\"total\":" + std::to_string(answer.total) + ",\"approx\":" + (answer.approx ? "true" : "false")
                    + ",\"index\":{\"state\":" + Json::escape(answer.index.state) + ",\"pending\":" + std::to_string(answer.index.pending) + ",\"progress\":" + std::to_string(answer.index.progress) + "}}";
                gathered.answers.push_back(std::move(answer));
            } catch (...) {
                reason = failure_reason(std::current_exception());
            }
        }
        if (!reason.empty()) skip_base(skipped, one.info, reason);
    }
    return gathered;
}

xnote::server::Handler guard(const xnote::api::CompleteRoutes* self, xnote::server::Response (xnote::api::CompleteRoutes::*route)(const xnote::server::Request&) const)
{
    return [self, route](const xnote::server::Request& request) {
        try {
            return (self->*route)(request);
        } catch (...) {
            return xnote::api::Errors::fromCurrent();
        }
    };
}

}

/* ------------------------------- setup ------------------------------- */

void xnote::api::CompleteRoutes::install(xnote::server::Router& router)
{
    const std::string base = "/api/v1/b/{b}";

    router.add(xnote::server::Method::Get, base + "/complete", guard(this, &xnote::api::CompleteRoutes::complete_));
    router.add(xnote::server::Method::Get, base + "/search/related", guard(this, &xnote::api::CompleteRoutes::related_));
    router.add(xnote::server::Method::Post, base + "/search/classify", guard(this, &xnote::api::CompleteRoutes::classify_));
    router.add(xnote::server::Method::Get, base + "/palette/recents", guard(this, &xnote::api::CompleteRoutes::getRecents_));
    router.add(xnote::server::Method::Put, base + "/palette/recents", guard(this, &xnote::api::CompleteRoutes::putRecents_));
    router.add(xnote::server::Method::Get, "/api/v1/search", guard(this, &xnote::api::CompleteRoutes::searchAll_));
}

/* ------------------------------- completion ------------------------------- */

xnote::server::Response xnote::api::CompleteRoutes::complete_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, false);
    const std::string q = HistoryTools::query(request, "q");
    const std::optional<xnote::search::complete::Field> field = xnote::search::complete::Complete::field(HistoryTools::query(request, "field"));
    const std::size_t limit = limit_of(request, XNOTE_COMPLETE_LIMIT, XNOTE_COMPLETE_LIMIT_MAX);
    const std::vector<std::string> kinds = kinds_of(request);
    xnote::search::complete::ValueQuery value;
    xnote::storage::BaseWorker* worker = target.worker;

    if (!field) HistoryTools::badRequest("field: word, title, tag, person, section or value");
    (void)xnote::search::Engine::parse(q); // SearchInvalidQuery
    if (*field == xnote::search::complete::Field::Value) {
        if (kinds.size() != 1) HistoryTools::badRequest("kinds: exactly one kind for value");
        value.kind = kinds.front();
        // the values of a path are read as stored: the masked fields of a vault entry would come out
        if (xnote::vault::entry::applies(target.info.mode, value.kind)) HistoryTools::badRequest("value: not for the entries of a vault");
        value.path = xnote::search::complete::Complete::path(HistoryTools::query(request, "prop"));
        value.table = HistoryTools::query(request, "table");
        if (value.path.empty()) HistoryTools::badRequest("prop: a dot path of 1 to 4 names");
        if (value.kind == "rows" && value.table.empty()) HistoryTools::badRequest("table: required for rows");
        if (value.kind != "rows" && !value.table.empty()) HistoryTools::badRequest("table: rows only");
        if (!value.table.empty()) HistoryTools::checkId(value.table);
    }
    const std::tuple<std::vector<Item>, std::uint64_t> found = HistoryTools::wait(worker->submit([worker, field, q, kinds, value, limit](xnote::storage::Repository& repository) {
        const xnote::search::complete::Complete complete(worker->getBase());
        std::vector<Item> items;

        switch (*field) {
            case xnote::search::complete::Field::Word: items = complete.words(q, limit); break;
            case xnote::search::complete::Field::Title: items = complete.titles(q, kinds, limit); break;
            case xnote::search::complete::Field::Tag: items = complete.tags(q, limit); break;
            case xnote::search::complete::Field::Person: items = complete.people(q, limit); break;
            case xnote::search::complete::Field::Section: items = complete.sections(q, limit); break;
            case xnote::search::complete::Field::Value: items = complete.values(value, q, limit); break;
        }
        return std::make_tuple(std::move(items), repository.getChangeNumber());
    }));
    static const char* names[] = {"word", "title", "tag", "person", "section", "value"};
    std::string items = "[";

    for (const Item& item: std::get<0>(found))
        items += (items.size() > 1 ? "," : "") + item_json(item);
    return HistoryTools::ok(200, Json::data("{\"field\":" + Json::escape(names[static_cast<int>(*field)]) + ",\"q\":" + Json::escape(q) + ",\"items\":" + items + "]}", std::get<1>(found)));
}

/* ------------------------------- related, classify ------------------------------- */

xnote::server::Response xnote::api::CompleteRoutes::related_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, false);
    const std::string kind = HistoryTools::query(request, "kind");
    const std::string id = HistoryTools::query(request, "id");
    const std::size_t limit = limit_of(request, XNOTE_RELATED_LIMIT_DEFAULT, XNOTE_RELATED_LIMIT_MAX);
    std::string lang = lang_of(request);
    xnote::storage::BaseWorker* worker = target.worker;

    HistoryTools::checkKind(kind);
    HistoryTools::checkId(id);
    const std::tuple<xnote::search::complete::RelatedList, std::uint64_t> found = HistoryTools::wait(worker->submit([worker, kind, id, lang, limit](xnote::storage::Repository& repository) {
        const std::string shown = lang.empty() ? xnote::api::SearchRoutes::baseLang(repository) : lang;

        return std::make_tuple(xnote::search::complete::Similar(worker->getBase()).related(kind, id, shown, limit), repository.getChangeNumber());
    }));
    const xnote::search::complete::RelatedList& list = std::get<0>(found);
    std::string results = "[";

    for (const xnote::search::complete::Related& related: list.results) {
        results += (results.size() > 1 ? "," : "") + std::string("{\"kind\":") + Json::escape(related.kind) + ",\"id\":" + Json::escape(related.id) + ",\"rev\":" + std::to_string(related.rev)
            + ",\"updated\":" + Json::escape(xnote::api::Wire::iso(related.updated)) + ",\"title\":" + Json::escape(related.title) + ",\"tags\":" + strings_json(related.tags)
            + ",\"score\":" + xnote::api::Wire::score(related.score) + ",\"shared\":" + strings_json(related.shared) + "}";
    }
    return HistoryTools::ok(200, Json::data("{\"results\":" + results + "],\"terms\":" + strings_json(list.terms) + "}", std::get<1>(found)));
}

xnote::server::Response xnote::api::CompleteRoutes::classify_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, false);
    const xnote::api::Json body = xnote::api::Json::parse(request.body);
    xnote::storage::BaseWorker* worker = target.worker;

    if (!body.isObject()) HistoryTools::badRequest("the body must be an object");
    const std::optional<std::string> text = body.getString("text");
    const std::optional<std::string> title = body.has("title") ? body.getString("title") : std::optional<std::string>("");

    if (!text) HistoryTools::badRequest("text: a string");
    if (!title) HistoryTools::badRequest("title: a string");
    if (text->size() + title->size() > XNOTE_CLASSIFY_TEXT_MAX) throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerPayloadTooLarge, "text: 64 KiB at most");
    const std::tuple<xnote::search::complete::Classified, std::uint64_t> found = HistoryTools::wait(worker->submit([worker, text, title](xnote::storage::Repository& repository) {
        return std::make_tuple(xnote::search::complete::Similar(worker->getBase()).classify(*title, *text), repository.getChangeNumber());
    }));
    const xnote::search::complete::Classified& classified = std::get<0>(found);
    const std::function<std::string(const std::vector<xnote::search::complete::Vote>&, const char*)> votes = [](const std::vector<xnote::search::complete::Vote>& list, const char* key) {
        std::string out = "[";

        for (const xnote::search::complete::Vote& vote: list)
            out += (out.size() > 1 ? "," : "") + std::string("{\"") + key + "\":" + Json::escape(vote.name) + ",\"score\":" + xnote::api::Wire::score(vote.score) + "}";
        return out + "]";
    };

    return HistoryTools::ok(200, Json::data("{\"section\":" + optional_text(classified.section) + ",\"confidence\":" + xnote::api::Wire::score(classified.confidence) + ",\"known\":" + std::to_string(classified.known)
        + ",\"sections\":" + votes(classified.sections, "section") + ",\"tags\":" + votes(classified.tags, "tag") + "}", std::get<1>(found)));
}

/* ------------------------------- recents ------------------------------- */

xnote::server::Response xnote::api::CompleteRoutes::getRecents_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, false);
    const std::uint64_t rev = HistoryTools::wait(target.worker->submit([](xnote::storage::Repository& repository) {return repository.getChangeNumber();}));

    return HistoryTools::ok(200, Json::data("{\"items\":" + strings_json(this->_recents.get(request.params.at("b"), reinterpret_cast<std::uintptr_t>(target.worker))) + "}", rev));
}

xnote::server::Response xnote::api::CompleteRoutes::putRecents_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, false);
    yyjson_doc* doc = yyjson_read(request.body.data(), request.body.size(), 0);
    std::vector<std::string> items;
    bool valid = false;

    if (doc != nullptr) {
        yyjson_val* list = yyjson_obj_get(yyjson_doc_get_root(doc), "items");
        yyjson_val* item = nullptr;
        yyjson_arr_iter it = yyjson_arr_iter_with(list);

        valid = yyjson_is_arr(list);
        while (valid && (item = yyjson_arr_iter_next(&it)) != nullptr && items.size() <= XNOTE_RECENTS_MAX) {
            valid = yyjson_is_str(item);
            if (valid) items.emplace_back(yyjson_get_str(item), yyjson_get_len(item));
        }
        yyjson_doc_free(doc);
    }
    if (!valid) HistoryTools::badRequest("items: an array of strings");
    items = xnote::search::complete::Recents::check(items);
    const std::uint64_t rev = HistoryTools::wait(target.worker->submit([](xnote::storage::Repository& repository) {return repository.getChangeNumber();}));

    this->_recents.put(request.params.at("b"), reinterpret_cast<std::uintptr_t>(target.worker), items);
    return HistoryTools::ok(200, Json::data("{\"items\":" + strings_json(items) + "}", rev));
}

/* ------------------------------- cross-base ------------------------------- */

xnote::server::Response xnote::api::CompleteRoutes::searchAll_(const xnote::server::Request& request) const
{
    const std::string from = HistoryTools::query(request, "from");
    const std::vector<xnote::api::Api::Listed> listed = this->_api.listed();
    xnote::search::Query query;

    if (from.empty()) HistoryTools::badRequest("from: the base of the window");

    const xnote::api::Api::Listed& origin = origin_of(listed, from);

    query.text = HistoryTools::query(request, "q");
    query.kinds = kinds_of(request);
    query.lang = lang_of(request);
    query.limit = limit_of(request, XNOTE_ALL_LIMIT_DEFAULT, XNOTE_ALL_LIMIT_MAX);
    (void)xnote::search::Engine::parse(query.text); // SearchInvalidQuery before any base is asked

    std::string skipped = "[";
    std::vector<Asked> asked = ask_bases(listed, origin, query, skipped); // every base asked at once
    const Gathered gathered = gather(asked, skipped);
    std::string query_json = gathered.queryJson;
    std::string results = "[";

    for (const xnote::search::complete::Merged& merged: xnote::search::complete::Merge::results(gathered.answers, query.limit)) {
        const std::string json = xnote::api::SearchRoutes::resultJson(merged.result);

        results += (results.size() > 1 ? "," : "") + std::string("{\"base\":") + Json::escape(merged.base) + "," + json.substr(1);
    }
    if (query_json.empty()) query_json = "{\"words\":[],\"tags\":[],\"kinds\":" + strings_json(query.kinds) + ",\"lang\":" + Json::escape(query.lang) + ",\"partial\":false}";
    return HistoryTools::ok(200, "{\"data\":{\"query\":" + query_json + ",\"results\":" + results + "],\"bases\":" + gathered.bases + "],\"skipped\":" + skipped + "],\"total\":" + std::to_string(gathered.total) + "},\"rev\":null}");
}
