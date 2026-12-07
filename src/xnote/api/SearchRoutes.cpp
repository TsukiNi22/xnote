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
##  @file SearchRoutes.cpp

File Description:
##  Search, index status and rebuild routes of one base
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/ContentSettings.hpp"
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/search/SearchType.hpp"
#include "xnote/api/HistoryTools.hpp"
#include "xnote/api/SearchRoutes.hpp"
#include "xnote/search/Engine.hpp"
#include "xnote/search/Index.hpp"
#include "xnote/search/Match.hpp"
#include "xnote/api/Errors.hpp"
#include "xnote/api/Wire.hpp"
#include "xnote/api/Json.hpp"
#include <functional>
#include <exception>
#include <algorithm>
#include <optional>
#include <charconv>
#include <cstdint>
#include <cstddef>
#include <utility>
#include <thread>
#include <chrono>
#include <string>
#include <vector>
#include <cmath>
#include <tuple>

#define XNOTE_SEARCH_LIMIT_DEFAULT 20
#define XNOTE_SEARCH_LIMIT_MAX 100
#define XNOTE_SEARCH_GROUP_DEFAULT 6
#define XNOTE_SEARCH_GROUP_MAX 20
#define XNOTE_SEARCH_KINDS_MAX 16
#define XNOTE_REBUILD_STEP 200 // ms of one rebuild step on the worker (the other requests run between two)

/* ------------------------------- job ------------------------------- */

struct xnote::api::SearchRoutes::Job {
    std::string id;
    std::string base;
    xnote::storage::BaseWorker* worker = nullptr;
    mutable std::mutex lock;
    std::string state = "running"; // running, done, failed
    int progress = 0;
    std::string stage = "clear";
    std::string result; // JSON text once done
    std::string error;  // JSON text once failed
    std::thread thread;
};

/* ------------------------------- helpers ------------------------------- */

namespace {

using xnote::api::HistoryTools;
using xnote::api::Json;

std::string job_json(const xnote::api::SearchRoutes::Job& job)
{
    std::lock_guard<std::mutex> state(job.lock);

    return "{\"id\":" + Json::escape(job.id) + ",\"kind\":\"search.rebuild\",\"base\":" + Json::escape(job.base) + ",\"state\":" + Json::escape(job.state) + ",\"progress\":" + std::to_string(job.progress)
        + ",\"stage\":" + Json::escape(job.stage) + ",\"result\":" + (job.result.empty() ? std::string("null") : job.result) + ",\"error\":" + (job.error.empty() ? std::string("null") : job.error) + "}";
}

// FNV-1a of what a cursor belongs to (q, kinds, lang, group)
std::string fingerprint(const xnote::server::Request& request)
{
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    char text[17] = {};

    for (const char* key: {"q", "kinds", "lang", "group"}) {
        for (const char c: std::string(key) + "=" + HistoryTools::query(request, key) + "\n") {
            hash ^= static_cast<unsigned char>(c);
            hash *= 0x100000001b3ULL;
        }
    }
    (void)std::to_chars(text, text + 16, hash, 16);
    return text;
}

// `o<offset>-<fingerprint>`: SearchInvalidCursor when it was not given by this query
std::size_t cursor_offset(const xnote::server::Request& request)
{
    const std::string cursor = HistoryTools::query(request, "cursor");
    std::size_t offset = 0;
    const std::size_t dash = cursor.find('-');

    if (cursor.empty()) return 0;
    if (cursor.size() > 64 || cursor[0] != 'o' || dash == std::string::npos || dash < 2 || dash > 5 || cursor.substr(dash + 1) != fingerprint(request))
        throw utils::exception::ErrorException(utils::exception::ExternalCode::SearchInvalidCursor);
    for (std::size_t i = 1; i < dash; ++i) {
        if (cursor[i] < '0' || cursor[i] > '9') throw utils::exception::ErrorException(utils::exception::ExternalCode::SearchInvalidCursor);
        offset = offset * 10 + static_cast<std::size_t>(cursor[i] - '0');
    }
    if (offset == 0 || offset >= XNOTE_SEARCH_PAGES_MAX) throw utils::exception::ErrorException(utils::exception::ExternalCode::SearchInvalidCursor);
    return offset;
}

xnote::search::Query query_of(const xnote::server::Request& request)
{
    xnote::search::Query query;
    const std::string limit = HistoryTools::query(request, "limit");
    const std::string group = HistoryTools::query(request, "group");

    query.text = HistoryTools::query(request, "q");
    query.kinds = HistoryTools::csv(HistoryTools::query(request, "kinds"), XNOTE_SEARCH_KINDS_MAX, "kinds");
    for (const std::string& kind: query.kinds)
        HistoryTools::checkKind(kind);
    query.lang = HistoryTools::query(request, "lang");
    if (!query.lang.empty()) {
        bool valid = query.lang.size() >= 2 && query.lang.size() <= 3;

        for (const char c: query.lang)
            valid = valid && c >= 'a' && c <= 'z';
        if (!valid) HistoryTools::badRequest("lang: 2 or 3 lower case letters");
    }
    if (group == "kind") query.group = true;
    else if (!group.empty()) HistoryTools::badRequest("group: kind");
    if (query.group) {
        const std::uint64_t value = limit.empty() ? XNOTE_SEARCH_GROUP_DEFAULT : HistoryTools::number(limit, "limit");

        query.perGroup = value == 0 || value > XNOTE_SEARCH_GROUP_MAX ? XNOTE_SEARCH_GROUP_MAX : static_cast<std::size_t>(value);
        if (!HistoryTools::query(request, "cursor").empty()) throw utils::exception::ErrorException(utils::exception::ExternalCode::SearchInvalidCursor);
    } else {
        const std::uint64_t value = limit.empty() ? XNOTE_SEARCH_LIMIT_DEFAULT : HistoryTools::number(limit, "limit");

        query.limit = value == 0 || value > XNOTE_SEARCH_LIMIT_MAX ? XNOTE_SEARCH_LIMIT_MAX : static_cast<std::size_t>(value);
        query.offset = cursor_offset(request);
    }
    return query;
}

std::string score_text(const double score)
{
    char text[32] = {};
    const std::to_chars_result end = std::to_chars(text, text + sizeof(text) - 1, std::round(score * 1000) / 1000, std::chars_format::fixed, 3);
    std::string out(text, end.ptr);

    while (out.size() > 1 && out.back() == '0' && out.find('.') != std::string::npos)
        out.pop_back();
    if (!out.empty() && out.back() == '.') out.pop_back();
    return out;
}

std::string strings_json(const std::vector<std::string>& values)
{
    std::string out = "[";

    for (std::size_t i = 0; i < values.size(); ++i)
        out += (i == 0 ? "" : ",") + Json::escape(values[i]);
    return out + "]";
}

std::string hit_json(const xnote::search::Hit& hit)
{
    std::string out = "{\"field\":" + Json::escape(hit.field) + ",\"text\":" + Json::escape(hit.text) + ",\"ranges\":[";

    for (std::size_t i = 0; i < hit.ranges.size(); ++i)
        out += std::string(i == 0 ? "" : ",") + "[" + std::to_string(hit.ranges[i].start) + "," + std::to_string(hit.ranges[i].end) + "]";
    return out + "],\"cut\":[" + (hit.cutBefore ? "true" : "false") + "," + (hit.cutAfter ? "true" : "false") + "]}";
}

std::string result_json(const xnote::search::Result& result)
{
    std::string out = "{\"kind\":" + Json::escape(result.kind) + ",\"id\":" + Json::escape(result.id) + ",\"rev\":" + std::to_string(result.rev) + ",\"updated\":" + Json::escape(xnote::api::Wire::iso(result.updated))
        + ",\"lang\":" + Json::escape(result.lang) + ",\"tier\":" + Json::escape(xnote::search::Match::tierName(result.tier)) + ",\"score\":" + score_text(result.score) + ",\"tags\":" + strings_json(result.tags)
        + ",\"title\":" + hit_json(result.title) + ",\"highlights\":[";

    for (std::size_t i = 0; i < result.highlights.size(); ++i)
        out += (i == 0 ? "" : ",") + hit_json(result.highlights[i]);
    return out + "]}";
}

std::string results_json(const xnote::search::Results& results)
{
    std::string out = "{\"query\":{\"words\":" + strings_json(results.words) + ",\"tags\":" + strings_json(results.tags) + ",\"kinds\":" + strings_json(results.kinds) + ",\"lang\":" + Json::escape(results.lang)
        + ",\"partial\":" + (results.partial ? "true" : "false") + "},\"results\":[";
    bool first = true;

    for (const xnote::search::Result& result: results.results) {
        out += (first ? "" : ",") + result_json(result);
        first = false;
    }
    out += "],\"groups\":[";
    first = true;
    for (const xnote::search::Group& group: results.groups) {
        out += std::string(first ? "" : ",") + "{\"kind\":" + Json::escape(group.kind) + ",\"count\":" + std::to_string(group.count) + ",\"results\":[";
        for (std::size_t i = 0; i < group.results.size(); ++i)
            out += (i == 0 ? "" : ",") + result_json(group.results[i]);
        out += "]}";
        first = false;
    }
    out += "],\"facets\":{\"kinds\":{";
    first = true;
    for (const auto &[kind, count]: results.facets.kinds) {
        out += (first ? "" : ",") + Json::escape(kind) + ":" + std::to_string(count);
        first = false;
    }
    out += "},\"tags\":[";
    for (std::size_t i = 0; i < results.facets.tags.size(); ++i)
        out += std::string(i == 0 ? "" : ",") + "{\"tag\":" + Json::escape(results.facets.tags[i].tag) + ",\"count\":" + std::to_string(results.facets.tags[i].count) + "}";
    return out + "]},\"total\":" + std::to_string(results.total) + ",\"approx\":" + (results.approx ? "true" : "false") + ",\"orFallback\":" + (results.orFallback ? "true" : "false")
        + ",\"suggestion\":" + (results.hasSuggestion ? Json::escape(results.suggestion) : std::string("null")) + ",\"completion\":" + Json::escape(results.completion)
        + ",\"index\":{\"state\":" + Json::escape(results.index.state) + ",\"pending\":" + std::to_string(results.index.pending) + ",\"progress\":" + std::to_string(results.index.progress) + "}}";
}

// The search language of a base without `lang`: author.lang of its content settings, else en
std::string base_lang(xnote::storage::Repository& repository)
{
    try {
        const std::optional<xnote::storage::Record> record = repository.get(xnote::notebook::ContentSettings::kind, xnote::notebook::ContentSettings::id);

        if (record && !record->deleted) return xnote::notebook::ContentSettings::authorLang(record->data);
    } catch (const utils::exception::IException&) { /* a base without settings */ }
    return "en";
}

bool damaged(const std::exception_ptr& error)
{
    try {
        std::rethrow_exception(error);
    } catch (const utils::exception::IException& e) {
        return e.getCode() == static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::SearchIndexDamaged);
    } catch (...) {
        return false;
    }
}

}

/* ------------------------------- wire ------------------------------- */

std::string xnote::api::SearchRoutes::resultJson(const xnote::search::Result& result)
{
    return result_json(result);
}

std::string xnote::api::SearchRoutes::queryJson(const xnote::search::Results& results)
{
    return "{\"words\":" + strings_json(results.words) + ",\"tags\":" + strings_json(results.tags) + ",\"kinds\":" + strings_json(results.kinds) + ",\"lang\":" + Json::escape(results.lang)
        + ",\"partial\":" + (results.partial ? "true" : "false") + "}";
}

std::string xnote::api::SearchRoutes::baseLang(xnote::storage::Repository& repository)
{
    return base_lang(repository);
}

/* ------------------------------- setup ------------------------------- */

namespace {

// A route + the answer of its exceptions
xnote::server::Handler guard(const xnote::api::SearchRoutes* self, xnote::server::Response (xnote::api::SearchRoutes::*route)(const xnote::server::Request&) const)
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

void xnote::api::SearchRoutes::install(xnote::server::Router& router)
{
    const std::string base = "/api/v1/b/{b}/search";

    router.add(xnote::server::Method::Get, base, guard(this, &xnote::api::SearchRoutes::search_));
    router.add(xnote::server::Method::Get, base + "/status", guard(this, &xnote::api::SearchRoutes::status_));
    router.add(xnote::server::Method::Post, base + "/rebuild", guard(this, &xnote::api::SearchRoutes::rebuild_));
}

void xnote::api::SearchRoutes::end(void)
{
    std::vector<std::shared_ptr<xnote::api::SearchRoutes::Job>> jobs;

    {
        std::lock_guard<std::mutex> lock(this->_lock);

        for (const auto &[id, job]: this->_jobs)
            jobs.push_back(job);
    }
    for (const std::shared_ptr<xnote::api::SearchRoutes::Job>& job: jobs)
        if (job->thread.joinable()) job->thread.join();
}

xnote::api::SearchRoutes::~SearchRoutes()
{
    this->end();
}

/* ------------------------------- routes ------------------------------- */

xnote::server::Response xnote::api::SearchRoutes::search_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, false);
    const xnote::search::Query query = query_of(request);
    xnote::storage::BaseWorker* worker = target.worker;
    std::tuple<xnote::search::Results, std::uint64_t> found;

    try {
        found = HistoryTools::wait(worker->submit([worker, query](xnote::storage::Repository& repository) {
            xnote::search::Query asked = query;

            if (asked.lang.empty()) asked.lang = base_lang(repository);
            return std::make_tuple(xnote::search::Engine(worker->getBase()).search(asked), repository.getChangeNumber());
        }));
    } catch (...) {
        const std::exception_ptr error = std::current_exception();

        if (damaged(error) && !worker->getBase().isReadOnly()) {
            try {
                (void)this->start_(request.params.at("b"), worker);
            } catch (const utils::exception::IException&) { /* a rebuild already runs */ }
        }
        std::rethrow_exception(error);
    }
    const xnote::search::Results& results = std::get<0>(found);
    const std::size_t next = query.offset + query.limit;
    const std::string cursor = !query.group && results.more && next < XNOTE_SEARCH_PAGES_MAX ? Json::escape("o" + std::to_string(next) + "-" + fingerprint(request)) : std::string("null");

    return HistoryTools::ok(200, "{\"data\":" + results_json(results) + ",\"rev\":" + std::to_string(std::get<1>(found)) + ",\"next\":" + cursor + "}");
}

xnote::server::Response xnote::api::SearchRoutes::status_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, false);
    xnote::storage::BaseWorker* worker = target.worker;
    const std::tuple<xnote::search::Status, std::uint64_t> read = HistoryTools::wait(worker->submit([worker](xnote::storage::Repository& repository) {
        const xnote::storage::Base& base = worker->getBase();

        if (!base.isReadOnly()) (void)xnote::search::Index::flush(base.getHandle());
        return std::make_tuple(xnote::search::Index::status(base.getHandle(), base.isReadOnly()), repository.getChangeNumber());
    }));
    const xnote::search::Status& status = std::get<0>(read);
    std::string job = "null";

    {
        std::lock_guard<std::mutex> lock(this->_lock);
        const auto last = this->_jobs.find(request.params.at("b"));

        if (last != this->_jobs.end()) job = job_json(*last->second);
    }
    return HistoryTools::ok(200, Json::data("{\"state\":" + Json::escape(status.state) + ",\"version\":" + std::to_string(status.version) + ",\"records\":" + std::to_string(status.records) + ",\"rows\":" + std::to_string(status.rows)
        + ",\"terms\":" + std::to_string(status.terms) + ",\"pending\":" + std::to_string(status.pending) + ",\"progress\":" + std::to_string(status.progress) + ",\"job\":" + job + "}", std::get<1>(read)));
}

xnote::server::Response xnote::api::SearchRoutes::rebuild_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, true);
    const std::string body = request.body;

    if (!body.empty() && body.find_first_not_of(" \t\r\n{}") != std::string::npos) HistoryTools::badRequest("the body must be empty or {}");
    const std::shared_ptr<xnote::api::SearchRoutes::Job> job = this->start_(request.params.at("b"), target.worker);
    const std::uint64_t rev = HistoryTools::wait(target.worker->submit([](xnote::storage::Repository& repository) {return repository.getChangeNumber();}));

    return HistoryTools::ok(202, Json::data(job_json(*job), rev));
}

/* ------------------------------- job ------------------------------- */

std::shared_ptr<xnote::api::SearchRoutes::Job> xnote::api::SearchRoutes::start_(const std::string& base, xnote::storage::BaseWorker* worker) const
{
    std::shared_ptr<xnote::api::SearchRoutes::Job> job = std::make_shared<xnote::api::SearchRoutes::Job>();

    job->base = base;
    job->worker = worker;
    {
        std::lock_guard<std::mutex> lock(this->_lock);
        const auto found = this->_jobs.find(base);

        if (found != this->_jobs.end()) {
            bool running = false;

            {
                std::lock_guard<std::mutex> state(found->second->lock);

                running = found->second->state == "running";
            }
            if (running) throw utils::exception::ErrorException(utils::exception::ExternalCode::SearchRebuildBusy);
            if (found->second->thread.joinable()) found->second->thread.join(); // it only has its last event to publish
        }
        job->id = "search-" + std::to_string(++this->_counter);
        this->_jobs[base] = job;
    }
    job->thread = std::thread([this, job]() {this->run_(job);});
    return job;
}

void xnote::api::SearchRoutes::publish_(const xnote::api::SearchRoutes::Job& job) const
{
    std::string json;

    if (!this->_publisher) return;
    {
        std::lock_guard<std::mutex> state(job.lock);

        json = "{\"id\":" + Json::escape(job.id) + ",\"kind\":\"search.rebuild\",\"base\":" + Json::escape(job.base) + ",\"state\":" + Json::escape(job.state) + ",\"progress\":" + std::to_string(job.progress) + ",\"stage\":" + Json::escape(job.stage) + "}";
    }
    this->_publisher("job", json);
}

void xnote::api::SearchRoutes::run_(const std::shared_ptr<xnote::api::SearchRoutes::Job>& job) const
{
    xnote::storage::BaseWorker* worker = job->worker;
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    const std::function<void(const char*, const int)> stage = [&](const char* name, const int progress) {
        {
            std::lock_guard<std::mutex> state(job->lock);

            job->stage = name;
            job->progress = progress;
        }
        this->publish_(*job);
    };

    try {
        int progress = 0;

        stage("clear", 0);
        do {
            progress = worker->submitBase([](xnote::storage::Base& base) {return xnote::search::Index::rebuild(base.getHandle(), std::chrono::milliseconds(XNOTE_REBUILD_STEP));}).get();
            stage("records", std::min(progress, 99) * 85 / 100);
        } while (progress < 100);
        stage("check", 85);
        if (!worker->submitBase([](xnote::storage::Base& base) {return xnote::search::Index::check(base.getHandle());}).get())
            throw utils::exception::ErrorException(utils::exception::ExternalCode::SearchIndexDamaged, "the rebuilt index fails its check");
        stage("save", 90);
        for (int wait = 0; wait < 300; ++wait) { // a sealed base: the worker saves 250 ms after the change; an Open base is never dirty
            if (!worker->submit([worker](xnote::storage::Repository&) {return worker->getBase().isDirty();}).get()) break;
            if (wait == 299) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "the base was not saved");
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        const xnote::search::Status status = worker->submitBase([](xnote::storage::Base& base) {return xnote::search::Index::status(base.getHandle(), false);}).get();
        const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();

        {
            std::lock_guard<std::mutex> state(job->lock);

            job->result = "{\"records\":" + std::to_string(status.records) + ",\"rows\":" + std::to_string(status.rows) + ",\"terms\":" + std::to_string(status.terms) + ",\"ms\":" + std::to_string(ms) + "}";
            job->state = "done";
            job->progress = 100;
        }
    } catch (...) {
        xnote::api::Failure failure;

        try {
            throw;
        } catch (const utils::exception::IException& e) {
            failure = xnote::api::Errors::describe(e);
        } catch (...) { /* the default: server.internal */ }
        std::lock_guard<std::mutex> state(job->lock);

        job->error = "{\"code\":" + Json::escape(failure.code) + ",\"message\":" + Json::escape(failure.message) + ",\"info\":" + (failure.info.empty() ? std::string("null") : failure.info) + "}";
        job->state = "failed";
    }
    this->publish_(*job);
}
