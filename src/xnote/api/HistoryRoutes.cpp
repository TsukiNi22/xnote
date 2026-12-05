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
##  @file HistoryRoutes.cpp
File Description:
##  History, revert, restore, trash and purge routes
\**************************************************************/
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/StorageType.hpp"
#include "xnote/api/HistoryRoutes.hpp"
#include "xnote/api/HistoryTools.hpp"
#include "xnote/storage/History.hpp"
#include "xnote/graph/Label.hpp"
#include "xnote/api/Errors.hpp"
#include "xnote/api/Wire.hpp"
#include "xnote/api/Json.hpp"
#include <condition_variable>
#include <functional>
#include <algorithm>
#include <optional>
#include <yyjson.h>
#include <cstdint>
#include <cstddef>
#include <utility>
#include <thread>
#include <chrono>
#include <string>
#include <vector>
#include <tuple>

#define XNOTE_PURGE_BATCH 5000 // revisions removed per job of the worker (the other requests run between two)
#define XNOTE_PURGE_KEEP_MAX 100000 // revisions kept per record at most
#define XNOTE_HISTORY_DEFAULT 100
#define XNOTE_HISTORY_MAX 1000

/* ------------------------------- job ------------------------------- */

struct xnote::api::HistoryRoutes::Job {
    std::string id;
    std::string base;
    xnote::storage::BaseWorker* worker = nullptr;
    xnote::storage::PurgeSpec spec;
    bool backup = false;
    mutable std::mutex lock;
    std::string state = "running"; // running, done, failed
    int progress = 0;
    std::string stage = "revisions";
    std::string result; // JSON text once done
    std::string error;  // JSON text once failed
    std::thread thread;
};

/* ------------------------------- helpers ------------------------------- */

namespace {

using xnote::api::HistoryTools;
using xnote::api::Json;

std::string revision_json(const xnote::storage::Revision& revision)
{
    return "{\"rev\":" + std::to_string(revision.rev) + ",\"date\":" + Json::escape(xnote::api::Wire::iso(revision.date)) + ",\"author\":" + Json::escape(revision.author.name)
        + ",\"ai\":" + (revision.author.ai ? "true" : "false") + ",\"op\":" + Json::escape(std::string(xnote::api::Wire::opName(revision.op)));
}

// The `limit` of a list: 1 to 1000, 100 without it, more than 1000 or 0 gives 1000
std::size_t limit_of(const xnote::server::Request& request)
{
    const std::string text = HistoryTools::query(request, "limit");
    const std::uint64_t value = text.empty() ? XNOTE_HISTORY_DEFAULT : HistoryTools::number(text, "limit");

    return value == 0 || value > XNOTE_HISTORY_MAX ? XNOTE_HISTORY_MAX : static_cast<std::size_t>(value);
}

std::string null_or(const std::string& json)
{
    return json.empty() || json == "\"\"" ? std::string("null") : json;
}

bool valid_kind(const std::string& kind)
{
    bool valid = !kind.empty() && kind.size() <= 32;

    for (const char c: kind)
        valid = valid && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_');
    return valid;
}

// The body of purge/plan and purge
struct PurgeBody {
    xnote::storage::PurgeSpec spec;
    bool backup = false;
    std::string author = "user";
};

PurgeBody parse_purge(const std::string& text)
{
    PurgeBody out;
    yyjson_doc* doc = text.empty() ? nullptr : yyjson_read(text.data(), text.size(), YYJSON_READ_NOFLAG);
    yyjson_val* root = doc != nullptr ? yyjson_doc_get_root(doc) : nullptr;
    std::size_t index = 0;
    std::size_t max = 0;
    yyjson_val* key = nullptr;
    yyjson_val* value = nullptr;
    std::string before;
    bool hasBefore = false;

    try {
        if (root == nullptr || !yyjson_is_obj(root)) HistoryTools::badRequest("the body must be a JSON object");
        yyjson_obj_foreach(root, index, max, key, value) {
            const std::string name(yyjson_get_str(key), yyjson_get_len(key));

            if (name == "author") {
                if (!yyjson_is_str(value)) HistoryTools::badRequest("author must be a string");
                if (yyjson_get_len(value) > 128) HistoryTools::badRequest("author is too long");
                if (yyjson_get_len(value) > 0) out.author.assign(yyjson_get_str(value), yyjson_get_len(value));
            } else if (name == "before") {
                if (!yyjson_is_str(value)) HistoryTools::badRequest("before must be a date");
                before.assign(yyjson_get_str(value), yyjson_get_len(value));
                hasBefore = true;
            } else if (name == "keep") {
                if (!yyjson_is_int(value) || yyjson_get_sint(value) < 1 || yyjson_get_sint(value) > XNOTE_PURGE_KEEP_MAX) HistoryTools::badRequest("keep: 1 to " + std::to_string(XNOTE_PURGE_KEEP_MAX));
                out.spec.keep = static_cast<std::uint64_t>(yyjson_get_sint(value));
            } else if (name == "kinds") {
                std::size_t at = 0;
                std::size_t count = 0;
                yyjson_val* item = nullptr;

                if (!yyjson_is_arr(value) || yyjson_arr_size(value) > 32) HistoryTools::badRequest("kinds must be a list of 32 kinds at most");
                yyjson_arr_foreach(value, at, count, item) {
                    const std::string kind = yyjson_is_str(item) ? std::string(yyjson_get_str(item), yyjson_get_len(item)) : std::string();

                    if (!valid_kind(kind)) HistoryTools::badRequest("kinds: invalid kind");
                    out.spec.kinds.push_back(kind);
                }
            } else if (name == "trash") {
                if (!yyjson_is_bool(value)) HistoryTools::badRequest("trash must be true or false");
                out.spec.trash = yyjson_get_bool(value);
            } else if (name == "backup") {
                if (!yyjson_is_bool(value)) HistoryTools::badRequest("backup must be true or false");
                out.backup = yyjson_get_bool(value);
            } else HistoryTools::badRequest("unknown member '" + name.substr(0, 40) + "'");
        }
        if (hasBefore == (out.spec.keep > 0)) HistoryTools::badRequest("give exactly one of before and keep");
        if (hasBefore) out.spec.before = HistoryTools::parseIso(before);
    } catch (...) {
        yyjson_doc_free(doc);
        throw;
    }
    yyjson_doc_free(doc);
    return out;
}

std::string job_json(const xnote::api::HistoryRoutes::Job& job)
{
    std::lock_guard<std::mutex> state(job.lock);

    return "{\"id\":" + Json::escape(job.id) + ",\"kind\":\"purge\",\"base\":" + Json::escape(job.base) + ",\"state\":" + Json::escape(job.state) + ",\"progress\":" + std::to_string(job.progress)
        + ",\"stage\":" + Json::escape(job.stage) + ",\"result\":" + (job.result.empty() ? std::string("null") : job.result) + ",\"error\":" + (job.error.empty() ? std::string("null") : job.error) + "}";
}

}

/* ------------------------------- setup ------------------------------- */

namespace {

// A route + the answer of its exceptions
xnote::server::Handler guard(const xnote::api::HistoryRoutes* self, xnote::server::Response (xnote::api::HistoryRoutes::*route)(const xnote::server::Request&) const)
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

void xnote::api::HistoryRoutes::install(xnote::server::Router& router)
{
    const std::string base = "/api/v1/b/{b}";
    router.add(xnote::server::Method::Get, base + "/{kind}/{id}/history", guard(this, &xnote::api::HistoryRoutes::history_));
    router.add(xnote::server::Method::Get, base + "/{kind}/{id}/history/{rev}", guard(this, &xnote::api::HistoryRoutes::revision_));
    router.add(xnote::server::Method::Post, base + "/{kind}/{id}/revert", guard(this, &xnote::api::HistoryRoutes::revert_));
    router.add(xnote::server::Method::Get, base + "/trash", guard(this, &xnote::api::HistoryRoutes::trash_));
    router.add(xnote::server::Method::Post, base + "/purge/plan", guard(this, &xnote::api::HistoryRoutes::plan_));
    router.add(xnote::server::Method::Get, base + "/purge", guard(this, &xnote::api::HistoryRoutes::last_));
    router.add(xnote::server::Method::Post, base + "/purge", [this](const xnote::server::Request& request) {
        try {
            return this->purge_(request);
        } catch (...) {
            return xnote::api::Errors::fromCurrent();
        }
    });
}

void xnote::api::HistoryRoutes::end(void)
{
    std::vector<std::shared_ptr<xnote::api::HistoryRoutes::Job>> jobs;

    {
        std::lock_guard<std::mutex> lock(this->_lock);

        for (const auto &[id, job]: this->_jobs)
            jobs.push_back(job);
    }
    for (const std::shared_ptr<xnote::api::HistoryRoutes::Job>& job: jobs)
        if (job->thread.joinable()) job->thread.join();
}

xnote::api::HistoryRoutes::~HistoryRoutes()
{
    this->end();
}

/* ------------------------------- history ------------------------------- */

xnote::server::Response xnote::api::HistoryRoutes::history_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, false);
    const std::string kind = request.params.at("kind");
    const std::string id = request.params.at("id");
    const std::size_t limit = limit_of(request);
    const std::string cursor = HistoryTools::query(request, "cursor");
    const std::uint64_t before = cursor.empty() ? 0 : HistoryTools::number(cursor, "cursor");
    xnote::storage::BaseWorker* worker = target.worker;

    HistoryTools::checkKind(kind);
    HistoryTools::checkId(id);
    if (!target.store->get(kind, id)) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound);
    const std::pair<std::vector<xnote::storage::Revision>, std::uint64_t> read = HistoryTools::wait(worker->submit([kind, id](xnote::storage::Repository& repository) {return std::make_pair(repository.history(kind, id), repository.getChangeNumber());}));
    std::string items;
    std::size_t count = 0;
    std::uint64_t last = 0;
    bool more = false;

    for (auto it = read.first.rbegin(); it != read.first.rend(); ++it) { // newest first
        if (!cursor.empty() && it->rev >= before) continue;
        if (count == limit) {
            more = true;
            break;
        }
        items += std::string(count == 0 ? "" : ",") + revision_json(*it) + "}";
        last = it->rev;
        ++count;
    }
    return HistoryTools::ok(200, "{\"data\":[" + items + "],\"rev\":" + std::to_string(read.second) + ",\"next\":" + (more ? "\"" + std::to_string(last) + "\"" : std::string("null")) + "}");
}

xnote::server::Response xnote::api::HistoryRoutes::revision_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, false);
    const std::string kind = request.params.at("kind");
    const std::string id = request.params.at("id");
    const std::uint64_t rev = HistoryTools::number(request.params.at("rev"), "revision");
    xnote::storage::BaseWorker* worker = target.worker;

    HistoryTools::checkKind(kind);
    HistoryTools::checkId(id);
    const std::pair<std::optional<xnote::storage::Revision>, std::optional<xnote::storage::Record>> read = HistoryTools::wait(worker->submit([worker, kind, id, rev](xnote::storage::Repository& repository) {
        return std::make_pair(xnote::storage::History(worker->getBase()).getRevision(kind, id, rev), repository.get(kind, id));
    }));

    if (!read.first || !read.second) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageRevisionNotFound);
    return HistoryTools::ok(200, "{\"data\":" + revision_json(*read.first) + ",\"data\":" + (read.first->op == xnote::storage::Op::Delete ? std::string("null") : read.first->data) + "}" + ",\"rev\":" + std::to_string(read.second->rev) + "}");
}

/* ------------------------------- revert ------------------------------- */

xnote::server::Response xnote::api::HistoryRoutes::revert_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, true);
    const std::string kind = request.params.at("kind");
    const std::string id = request.params.at("id");
    const std::uint64_t current = HistoryTools::ifMatch(request);
    const xnote::api::Json body = request.body.empty() ? xnote::api::Json::parse("{}") : xnote::api::Json::parse(request.body);
    xnote::storage::Author author;
    std::optional<std::uint64_t> asked;
    xnote::storage::BaseWorker* worker = target.worker;

    HistoryTools::checkKind(kind);
    HistoryTools::checkId(id);
    if (!body.isObject()) HistoryTools::badRequest("the body must be a JSON object");
    author.name = HistoryTools::author(&body, request);
    if (body.has("rev")) {
        const std::optional<std::int64_t> number = body.getInt("rev");

        if (!number || *number < 1) HistoryTools::badRequest("rev must be a positive integer");
        asked = static_cast<std::uint64_t>(*number);
    }
    const std::optional<xnote::storage::Record> record = target.store->get(kind, id);

    if (!record) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound);
    const std::optional<xnote::storage::Revision> snapshot = HistoryTools::wait(worker->submit([worker, kind, id, asked](xnote::storage::Repository& repository) -> std::optional<xnote::storage::Revision> {
        if (asked) return xnote::storage::History(worker->getBase()).getRevision(kind, id, *asked);
        const std::vector<xnote::storage::Revision> all = repository.history(kind, id);

        for (auto it = all.rbegin(); it != all.rend(); ++it) // the latest one that is not a deletion
            if (it->op != xnote::storage::Op::Delete) return *it;
        return std::nullopt;
    }));

    if (!snapshot) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageRevisionNotFound);
    if (snapshot->op == xnote::storage::Op::Delete) HistoryTools::badRequest("this revision is a deletion: use DELETE");
    if (current != record->rev) _unlikely
        return HistoryTools::conflict(*target.store, kind, id, utils::exception::ErrorException(utils::exception::ExternalCode::StorageConflict, "current revision " + std::to_string(record->rev)));
    if (!record->deleted && (!asked || snapshot->rev == record->rev)) // nothing to bring back
        return HistoryTools::ok(200, Json::data(xnote::api::Wire::record(*record), record->rev));
    try {
        const xnote::storage::Record written = target.store->update(kind, id, snapshot->data, current, author, xnote::storage::Op::Revert);

        return HistoryTools::ok(200, Json::data(xnote::api::Wire::record(written), written.rev));
    } catch (const utils::exception::IException& e) {
        if (HistoryTools::isConflict(e)) return HistoryTools::conflict(*target.store, kind, id, e);
        throw;
    }
}

/* ------------------------------- trash ------------------------------- */

xnote::server::Response xnote::api::HistoryRoutes::trash_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, false);
    const std::string kind = HistoryTools::query(request, "kind");
    const std::size_t limit = limit_of(request);
    const std::string cursor = HistoryTools::query(request, "cursor");
    const std::size_t from = cursor.empty() ? 0 : static_cast<std::size_t>(HistoryTools::number(cursor, "cursor"));
    xnote::storage::BaseWorker* worker = target.worker;

    if (!kind.empty() && !valid_kind(kind)) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageInvalidKind);
    const std::pair<std::vector<xnote::storage::Trashed>, std::uint64_t> read = HistoryTools::wait(worker->submit([worker, kind](xnote::storage::Repository& repository) {
        return std::make_pair(xnote::storage::History(worker->getBase()).listDeleted(kind), repository.getChangeNumber());
    }));
    std::string items;
    const std::size_t to = std::min(read.first.size(), from + limit);

    for (std::size_t i = from; i < to; ++i) {
        const xnote::storage::Trashed& item = read.first[i];

        items += std::string(i == from ? "" : ",") + "{\"kind\":" + Json::escape(item.kind) + ",\"id\":" + Json::escape(item.id) + ",\"rev\":" + std::to_string(item.rev) + ",\"date\":" + Json::escape(xnote::api::Wire::iso(item.date))
            + ",\"author\":" + Json::escape(item.author.name) + ",\"ai\":" + (item.author.ai ? "true" : "false") + ",\"label\":" + null_or(xnote::graph::Label::of(item.data, "")) + "}";
    }
    return HistoryTools::ok(200, "{\"data\":[" + items + "],\"rev\":" + std::to_string(read.second) + ",\"next\":" + (to < read.first.size() ? "\"" + std::to_string(to) + "\"" : std::string("null")) + "}");
}

/* ------------------------------- purge ------------------------------- */

xnote::server::Response xnote::api::HistoryRoutes::plan_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, true);
    const PurgeBody body = parse_purge(request.body);
    xnote::storage::BaseWorker* worker = target.worker;
    const xnote::storage::PurgeSpec spec = body.spec;
    const std::tuple<xnote::storage::PurgeCount, std::uint64_t, bool, std::uint64_t> read = HistoryTools::wait(worker->submit([worker, spec](xnote::storage::Repository& repository) {
        const xnote::storage::History history(worker->getBase());

        return std::make_tuple(history.purgePlan(spec), history.fileSize(), history.hasBackup(), repository.getChangeNumber());
    }));

    return HistoryTools::ok(200, "{\"data\":{\"revisions\":" + std::to_string(std::get<0>(read).revisions) + ",\"records\":" + std::to_string(std::get<0>(read).records) + ",\"size\":" + std::to_string(std::get<1>(read))
        + ",\"backup\":" + (std::get<2>(read) ? "true" : "false") + "},\"rev\":" + std::to_string(std::get<3>(read)) + "}");
}

xnote::server::Response xnote::api::HistoryRoutes::purge_(const xnote::server::Request& request)
{
    const xnote::api::Target target = HistoryTools::target(this->_api, request, true);
    const PurgeBody body = parse_purge(request.body);
    std::shared_ptr<xnote::api::HistoryRoutes::Job> job = std::make_shared<xnote::api::HistoryRoutes::Job>();

    job->base = request.params.at("b");
    job->worker = target.worker;
    job->spec = body.spec;
    job->backup = body.backup;
    {
        std::lock_guard<std::mutex> lock(this->_lock);
        const auto found = this->_jobs.find(job->base);

        if (found != this->_jobs.end()) {
            bool running = false;

            {
                std::lock_guard<std::mutex> state(found->second->lock);

                running = found->second->state == "running";
            }
            if (running) throw utils::exception::ErrorException(utils::exception::ExternalCode::StoragePurgeBusy);
            if (found->second->thread.joinable()) found->second->thread.join(); // it only has its last event to publish
        }
        job->id = "purge-" + std::to_string(++this->_counter);
        this->_jobs[job->base] = job;
    }
    job->thread = std::thread([this, job]() {this->run_(job);});
    return HistoryTools::ok(202, Json::data(job_json(*job), 0));
}

xnote::server::Response xnote::api::HistoryRoutes::last_(const xnote::server::Request& request) const
{
    (void)HistoryTools::target(this->_api, request, false);
    std::lock_guard<std::mutex> lock(this->_lock);
    const auto found = this->_jobs.find(request.params.at("b"));

    return HistoryTools::ok(200, Json::data(found == this->_jobs.end() ? std::string("null") : job_json(*found->second), 0));
}

void xnote::api::HistoryRoutes::publish_(const xnote::api::HistoryRoutes::Job& job) const
{
    std::string json;

    if (!this->_publisher) return;
    {
        std::lock_guard<std::mutex> state(job.lock);

        json = "{\"id\":" + Json::escape(job.id) + ",\"kind\":\"purge\",\"base\":" + Json::escape(job.base) + ",\"state\":" + Json::escape(job.state) + ",\"progress\":" + std::to_string(job.progress) + ",\"stage\":" + Json::escape(job.stage) + "}";
    }
    this->_publisher("job", json);
}

void xnote::api::HistoryRoutes::run_(const std::shared_ptr<xnote::api::HistoryRoutes::Job>& job) const
{
    xnote::storage::BaseWorker* worker = job->worker;
    const xnote::storage::PurgeSpec spec = job->spec;
    const std::function<void(const char*, const int)> stage = [&](const char* name, const int progress) {
        {
            std::lock_guard<std::mutex> state(job->lock);

            job->stage = name;
            job->progress = progress;
        }
        this->publish_(*job);
    };

    try {
        const xnote::storage::PurgeCount plan = worker->submit([worker, spec](xnote::storage::Repository&) {return xnote::storage::History(worker->getBase()).purgePlan(spec);}).get();
        const std::uint64_t before = worker->submit([worker](xnote::storage::Repository&) {return xnote::storage::History(worker->getBase()).fileSize();}).get();
        std::uint64_t revisions = 0;
        std::uint64_t records = 0;
        std::uint64_t blobs = 0;
        std::size_t step = 0;

        stage("revisions", 0);
        do {
            step = worker->submit([worker, spec](xnote::storage::Repository&) {return xnote::storage::History(worker->getBase()).purgeRevisions(spec, XNOTE_PURGE_BATCH);}).get();
            revisions += step;
            stage("revisions", plan.revisions == 0 ? 40 : static_cast<int>(std::min<std::uint64_t>(40, revisions * 40 / plan.revisions)));
        } while (step > 0);
        if (spec.trash) {
            stage("trash", 40);
            do {
                step = worker->submit([worker, spec](xnote::storage::Repository&) {return xnote::storage::History(worker->getBase()).purgeTrash(spec, 500);}).get();
                records += step;
                stage("trash", plan.records == 0 ? 55 : 40 + static_cast<int>(std::min<std::uint64_t>(15, records * 15 / plan.records)));
            } while (step > 0);
        }
        stage("blobs", 55);
        if (this->_sweep) blobs = this->_sweep(job->base);
        stage("vacuum", 65);
        worker->submit([worker](xnote::storage::Repository&) {xnote::storage::History(worker->getBase()).compact();}).get();
        if (job->backup) (void)worker->submit([worker](xnote::storage::Repository&) {return xnote::storage::History(worker->getBase()).removeBackup();}).get();
        stage("save", 85);
        for (int wait = 0; wait < 300; ++wait) { // a sealed base: the worker saves 250 ms after the change; an Open base is never dirty
            if (!worker->submit([worker](xnote::storage::Repository&) {return worker->getBase().isDirty();}).get()) break;
            if (wait == 299) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "the base was not saved");
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        const std::uint64_t after = worker->submit([worker](xnote::storage::Repository&) {return xnote::storage::History(worker->getBase()).fileSize();}).get();
        const bool backup = worker->submit([worker](xnote::storage::Repository&) {return xnote::storage::History(worker->getBase()).hasBackup();}).get();

        {
            std::lock_guard<std::mutex> state(job->lock);

            job->result = "{\"revisions\":" + std::to_string(revisions) + ",\"records\":" + std::to_string(records) + ",\"blobs\":" + std::to_string(blobs) + ",\"backup\":" + (backup ? "true" : "false")
                + ",\"size\":{\"before\":" + std::to_string(before) + ",\"after\":" + std::to_string(after) + "}}";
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
