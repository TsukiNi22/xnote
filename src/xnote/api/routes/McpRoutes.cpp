/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file McpRoutes.cpp

File Description:
##  /mcp starts and stops the listener, /mcp/log and /mcp/inbox read and answer the journal
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/api/routes/HistoryTools.hpp"
#include "xnote/api/routes/McpRoutes.hpp"
#include "xnote/api/wire/Errors.hpp"
#include "xnote/api/wire/Json.hpp"
#include "xnote/api/wire/Wire.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/mcp/Journal.hpp"
#include "xnote/storage/Sql.hpp"

namespace {

using xnote::api::HistoryTools;
using xnote::api::Json;

constexpr std::size_t LOG_SHOWN = 200;
constexpr std::size_t AUTHOR_MAX = 128;

// The unlocked Notebook base of an id, its worker
xnote::api::Target base_of(const xnote::api::Api& api, const std::string& id, const bool write)
{
    xnote::server::Request request;

    request.params["b"] = id;

    const xnote::api::Target target = HistoryTools::target(api, request, write);

    if (HistoryTools::mode(target) != "notebook") HistoryTools::badRequest("mcp: a Notebook base only");
    return target;
}

// fn(sqlite handle) on the worker of the base
template<typename Fn>
std::invoke_result_t<Fn, sqlite3*> journal(const xnote::api::Target& target, const bool write, Fn fn)
{
    return HistoryTools::wait(target.worker->submitBase([write, fn](xnote::storage::Base& base) {
        return fn(write ? xnote::storage::sql::writable(base) : xnote::storage::sql::readable(base));
    }));
}

std::string call_json(const xnote::mcp::Call& call)
{
    return "{\"id\":" + std::to_string(call.id) + ",\"at\":" + Json::escape(xnote::api::Wire::iso(call.date)) + ",\"tool\":" + Json::escape(call.tool) + ",\"args\":" + Json::escape(call.args)
        + ",\"mode\":" + Json::escape(call.mode) + ",\"result\":" + Json::escape(call.result) + ",\"note\":" + Json::escape(call.note) + "}";
}

std::string proposal_json(const xnote::mcp::Proposal& one)
{
    return "{\"id\":" + std::to_string(one.id) + ",\"at\":" + Json::escape(xnote::api::Wire::iso(one.date)) + ",\"author\":" + Json::escape(one.author) + ",\"kind\":" + Json::escape(one.kind)
        + ",\"page\":" + Json::escape(one.page) + ",\"target\":" + Json::escape(one.title) + ",\"rev\":" + std::to_string(one.rev) + ",\"status\":" + Json::escape(one.status)
        + ",\"before\":" + Json::escape(one.before) + ",\"after\":" + Json::escape(one.after) + "}";
}

template<typename T, typename Fn>
std::string list_json(const std::vector<T>& values, Fn one)
{
    std::string out = "[";

    for (const T& value: values)
        out += (out.size() == 1 ? "" : ",") + one(value);
    return out + "]";
}

}

namespace {

// A route + the answer of its exceptions; the inbox and the settings are never reachable by a tool
xnote::server::Handler guard(xnote::api::McpRoutes* self, xnote::server::Response (xnote::api::McpRoutes::*route)(const xnote::server::Request&))
{
    return [self, route](const xnote::server::Request& request) {
        try {
            if (request.ai) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "not a tool");
            return (self->*route)(request);
        } catch (...) {
            return xnote::api::Errors::fromCurrent();
        }
    };
}

}

void xnote::api::McpRoutes::install(xnote::server::Router& router)
{
    this->_router = &router;
    router.add(xnote::server::Method::Get, "/api/v1/mcp", guard(this, &xnote::api::McpRoutes::settings_));
    router.add(xnote::server::Method::Put, "/api/v1/mcp", guard(this, &xnote::api::McpRoutes::update_));
    router.add(xnote::server::Method::Get, "/api/v1/mcp/log", guard(this, &xnote::api::McpRoutes::log_));
    router.add(xnote::server::Method::Get, "/api/v1/mcp/inbox", guard(this, &xnote::api::McpRoutes::inbox_));
    router.add(xnote::server::Method::Post, "/api/v1/mcp/inbox", guard(this, &xnote::api::McpRoutes::resolve_));
}

void xnote::api::McpRoutes::stop(void) noexcept
{
    const std::lock_guard<std::mutex> lock(this->_lock);

    this->_listener.stop();
}

xnote::api::McpRoutes::~McpRoutes() noexcept
{
    this->stop();
}

std::string xnote::api::McpRoutes::state_(void) const
{
    const bool on = this->_listener.getPort() != 0;

    return std::string("{\"enabled\":") + (on ? "true" : "false") + ",\"base\":" + Json::escape(this->_scope.base) + ",\"mode\":" + Json::escape(xnote::mcp::modeName(this->_scope.mode))
        + ",\"author\":" + Json::escape(this->_scope.author) + ",\"port\":" + std::to_string(this->_listener.getPort()) + ",\"url\":" + (on ? Json::escape(this->_listener.getUrl()) : std::string("null"))
        + ",\"token\":" + (on ? Json::escape(this->_listener.getToken()) : std::string("null")) + "}";
}

std::optional<std::string> xnote::api::McpRoutes::serve_(const std::string_view message)
{
    xnote::mcp::Scope scope;
    xnote::mcp::Services services;

    {
        const std::lock_guard<std::mutex> lock(this->_scopeLock);

        scope = this->_scope;
    }
    services.dispatch = [this](xnote::server::Request& request) {
        try {
            return this->_router->dispatch(request);
        } catch (...) {
            return xnote::api::Errors::fromCurrent();
        }
    };
    services.log = [this, &scope](const xnote::mcp::Call& call) {
        try {
            (void)journal(base_of(this->_api, scope.base, true), true, [call](sqlite3* db) {
                xnote::mcp::Journal::log(db, call);
                return true;
            });
            if (this->_publisher) this->_publisher("mcp", "{\"base\":" + Json::escape(scope.base) + "}");
        } catch (...) { /* a locked or read-only base keeps no log; the call was already answered or refused */ }
    };
    services.propose = [this, &scope](const xnote::mcp::Proposal& proposal) {
        return journal(base_of(this->_api, scope.base, true), true, [proposal](sqlite3* db) {return xnote::mcp::Journal::add(db, proposal);});
    };

    xnote::mcp::NoteTools tools(scope, services);

    return xnote::mcp::Protocol::handle(message, tools);
}

xnote::server::Response xnote::api::McpRoutes::settings_(const xnote::server::Request& request)
{
    (void)request;

    const std::lock_guard<std::mutex> lock(this->_lock);

    return HistoryTools::ok(200, "{\"data\":" + this->state_() + "}");
}

xnote::server::Response xnote::api::McpRoutes::update_(const xnote::server::Request& request)
{
    const Json body = Json::parse(request.body);
    const std::optional<std::string> enabled = body.getRaw("enabled");

    if (!enabled || (*enabled != "true" && *enabled != "false")) HistoryTools::badRequest("enabled: true or false");
    if (*enabled == "false") {
        this->stop();
        return this->settings_(request);
    }

    xnote::mcp::Scope scope;
    const std::optional<xnote::mcp::Mode> mode = xnote::mcp::modeOf(body.getString("mode").value_or("read"));
    const std::int64_t port = body.getInt("port").value_or(0);

    scope.base = body.getString("base").value_or("");
    scope.author = body.getString("author").value_or("");
    if (!mode) HistoryTools::badRequest("mode: read, append, propose, full-propose or full");
    if (port != 0 && (port < 1024 || port > 65535)) HistoryTools::badRequest("port: 0 or 1024 to 65535");
    if (scope.author.empty() || scope.author.size() > AUTHOR_MAX) HistoryTools::badRequest("author: 1 to 128 bytes");
    scope.mode = *mode;
    scope.sensitive = (base_of(this->_api, scope.base, false).info.level & 2) != 0;

    const std::lock_guard<std::mutex> lock(this->_lock);

    this->_listener.stop(); // before the scope changes: no call runs with half of it
    {
        const std::lock_guard<std::mutex> scopeLock(this->_scopeLock);

        this->_scope = scope;
    }
    this->_listener.start(static_cast<std::uint16_t>(port), [this](const std::string_view message) {return this->serve_(message);});
    return HistoryTools::ok(200, "{\"data\":" + this->state_() + "}");
}

xnote::server::Response xnote::api::McpRoutes::log_(const xnote::server::Request& request)
{
    const xnote::api::Target target = base_of(this->_api, HistoryTools::query(request, "base"), false);
    const std::vector<xnote::mcp::Call> calls = journal(target, false, [](sqlite3* db) {return xnote::mcp::Journal::calls(db, LOG_SHOWN);});

    return HistoryTools::ok(200, "{\"data\":" + list_json(calls, call_json) + "}");
}

xnote::server::Response xnote::api::McpRoutes::inbox_(const xnote::server::Request& request)
{
    const xnote::api::Target target = base_of(this->_api, HistoryTools::query(request, "base"), false);
    const std::vector<xnote::mcp::Proposal> proposals = journal(target, false, [](sqlite3* db) {return xnote::mcp::Journal::proposals(db);});

    return HistoryTools::ok(200, "{\"data\":" + list_json(proposals, proposal_json) + "}");
}

xnote::server::Response xnote::api::McpRoutes::resolve_(const xnote::server::Request& request)
{
    const Json body = Json::parse(request.body);
    const std::string id = body.getString("base").value_or("");
    const std::string action = body.getString("action").value_or("");
    const std::int64_t number = body.getInt("id").value_or(0);
    const xnote::api::Target target = base_of(this->_api, id, true);
    const std::optional<xnote::mcp::Proposal> found = journal(target, false, [number](sqlite3* db) {return xnote::mcp::Journal::get(db, number);});

    if (action != "accept" && action != "refuse") HistoryTools::badRequest("action: accept or refuse");
    if (!found || found->status != "pending") throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound, "proposal");

    xnote::mcp::Proposal one = *found;

    if (action == "accept") {
        one.after = body.getString("after").value_or(one.after); // edited by the user before accepting

        xnote::server::Request write;
        std::string data = "{\"body\":" + Json::escape(one.after) + ",\"title\":" + Json::escape(one.title);

        if (!one.tags.empty()) data += ",\"tags\":" + list_json(one.tags, [](const std::string& tag) {return Json::escape(tag);});
        write.method = one.kind == "create" ? xnote::server::Method::Post : xnote::server::Method::Patch;
        write.path = "/api/v1/b/" + id + "/pages" + (one.kind == "create" ? std::string() : "/" + one.page);
        write.body = "{\"data\":" + data + "},\"author\":" + Json::escape(one.author) + "}";
        write.ai = true; // the text is the AI's, the history says so
        if (one.kind != "create") write.headers["if-match"] = std::to_string(one.rev); // the page moved since: 409, the user decides

        const xnote::server::Response written = this->_router->dispatch(write);

        if (written.status >= 300) return written;
    }
    (void)journal(target, true, [number, action, after = one.after](sqlite3* db) {
        xnote::mcp::Journal::resolve(db, number, action == "accept" ? "accepted" : "refused", after);
        return true;
    });
    return HistoryTools::ok(200, "{\"data\":null}");
}
