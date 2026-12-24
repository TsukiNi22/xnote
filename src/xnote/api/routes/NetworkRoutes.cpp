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
##  @file NetworkRoutes.cpp

File Description:
##  Sources and network over the API
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/api/routes/NetworkRoutes.hpp"
#include "xnote/net/search/Search.hpp"  // xnote::net::search
#include "xnote/api/wire/Errors.hpp"    // xnote::api::Errors
#include "xnote/api/wire/Json.hpp"      // xnote::api::Json::escape
#include "xnote/core/json/Doc.hpp"      // xnote::json::Doc
#include "xnote/osint/Lookups.hpp"      // xnote::osint::lookup, isLookup, lookupNames
#include "xnote/links/Links.hpp"        // xnote::links::check, read
#include <functional>                   // std::function
#include <algorithm>                    // std::find

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::api::Json;
using xnote::json::Doc;
using xnote::server::Request;
using xnote::server::Response;
namespace net = xnote::net;
namespace osint = xnote::osint;
namespace search = xnote::net::search;
namespace links = xnote::links;

namespace {
const std::string KIND = "network";
const std::string ID = "sources";

Doc body_of(const Request& request)
{
    std::optional<Doc> doc = Doc::parse(request.body);

    if (!doc) throw ErrorException(ExternalCode::ApiBadRequest, "the body must be a JSON object");
    return std::move(*doc);
}

std::string text(const Doc& doc, const std::string_view key)
{
    return std::string(Doc::text(doc.root(), key).value_or(""));
}

Response answer(const std::string& data)
{
    Response response;

    response.headers["Cache-Control"] = "no-store";
    response.body = "{\"data\":{" + data + "}}";
    return response;
}

std::string member(const std::string_view name, const std::string_view value)
{
    return "\"" + std::string(name) + "\":" + Json::escape(value);
}

std::string strings(const std::vector<std::string>& values)
{
    std::string out = "[";

    for (const std::string& value: values)
        out += (out.size() > 1 ? "," : "") + Json::escape(value);
    return out + "]";
}

std::string rows_of(const std::vector<osint::Row>& rows)
{
    std::string out = "[";

    for (const osint::Row& row: rows)
        out += (out.size() > 1 ? ",{" : "{") + member("kind", row.kind) + "," + member("value", row.value) + ","
            + member("name", row.name.empty() ? row.value : row.name) + "," + member("url", row.url) + "," + member("note", row.note) + "}";
    return out + "]";
}

std::string result_of(const search::Result& result, const std::size_t index)
{
    return "{" + member("id", std::to_string(index)) + "," + member("title", result.title) + "," + member("url", result.url) + ","
        + member("snippet", result.snippet) + "," + member("date", result.date) + "," + member("source", result.source) + ","
        + member("author", result.author) + "," + member("license", result.license) + "," + member("kind", result.kind) + ","
        + member("lat", result.latitude) + "," + member("lon", result.longitude) + "," + member("status", result.status) + ","
        + member("size", result.size) + ",\"paragraphs\":" + strings(result.paragraphs) + "}";
}
} // namespace

void xnote::api::NetworkRoutes::install(xnote::server::Router& router)
{
    using Route = Response (xnote::api::NetworkRoutes::*)(const Request&) const;
    const std::function<void(const xnote::server::Method, const std::string&, Route)> add = [this, &router](const xnote::server::Method method, const std::string& path, Route route) {
        router.add(method, path, [this, route](const Request& request) {
            try {
                return (this->*route)(request);
            } catch (...) {
                return xnote::api::Errors::fromCurrent();
            }
        });
    };

    add(xnote::server::Method::Get, "/api/v1/b/{b}/network", &xnote::api::NetworkRoutes::settings_);
    add(xnote::server::Method::Put, "/api/v1/b/{b}/network", &xnote::api::NetworkRoutes::store_);
    add(xnote::server::Method::Post, "/api/v1/b/{b}/links/check", &xnote::api::NetworkRoutes::check_);
    add(xnote::server::Method::Post, "/api/v1/b/{b}/links/reader", &xnote::api::NetworkRoutes::reader_);
    add(xnote::server::Method::Post, "/api/v1/b/{b}/websearch", &xnote::api::NetworkRoutes::search_);
    add(xnote::server::Method::Get, "/api/v1/b/{b}/osint/tools", &xnote::api::NetworkRoutes::tools_);
    add(xnote::server::Method::Post, "/api/v1/b/{b}/osint/run", &xnote::api::NetworkRoutes::run_);
}

xnote::api::NetworkRoutes::Target xnote::api::NetworkRoutes::target_(const std::string& id) const
{
    xnote::api::BaseInfo info;
    Target target;

    if (!this->_api.find(id, info, target.store)) throw ErrorException(ExternalCode::ApiBaseNotFound);
    const std::optional<xnote::storage::Record> record = target.store->get(KIND, ID);

    target.settings = net::readSettings(record && !record->deleted ? std::string_view(record->data) : std::string_view("{}"));
    target.mode = info.mode;
    target.level = info.level;
    target.readOnly = info.readOnly;
    return target;
}

std::string xnote::api::NetworkRoutes::proxy_(const net::Settings& settings) const
{
    if (settings.route == net::Route::Direct) return "";
    if (settings.route == net::Route::Tor) return this->_proxy.tor();
    // never a direct request when the proxy of the user is missing
    if (settings.socks.empty()) throw ErrorException(ExternalCode::NetInvalidUrl, "no SOCKS5 proxy: Settings, Sources & network");
    return settings.socks;
}

std::string xnote::api::NetworkRoutes::open_(const Target& target, const std::string_view source, const bool confirmed) const
{
    // a vault base never searches nor looks anything up
    if (target.mode == "vault") throw ErrorException(ExternalCode::NetDisabled, "not in a vault base");
    if (std::find(target.settings.disabled.begin(), target.settings.disabled.end(), source) != target.settings.disabled.end())
        throw ErrorException(ExternalCode::NetDisabled, "this source is off in the settings of the base");
    net::checkRun(target.settings, target.level, net::Confirm{confirmed, confirmed});
    return this->proxy_(target.settings);
}

Response xnote::api::NetworkRoutes::settings_(const Request& request) const
{
    const Target target = this->target_(request.params.at("b"));
    const net::TorStatus tor = this->_proxy.status();

    return answer("\"settings\":" + net::writeSettings(target.settings, false) + ",\"level\":" + std::to_string(target.level)
        + ",\"tor\":{\"available\":" + (tor.available ? "true" : "false") + ",\"running\":" + (tor.running ? "true" : "false")
        + ",\"progress\":" + std::to_string(tor.progress) + "," + member("source", tor.source) + "}");
}

Response xnote::api::NetworkRoutes::store_(const Request& request) const
{
    static constexpr std::string_view KEYS[] = {"route", "socks", "searxng", "hibpKey", "scripts", "lookups", "disabled"};
    const Target target = this->target_(request.params.at("b"));
    const Doc body = body_of(request);
    xnote::storage::Author author;

    if (target.readOnly) throw ErrorException(ExternalCode::StorageReadOnly);
    // the SearXNG instance is the one address which may be local: a paired device does not choose it
    if (request.remote && Doc::member(body.root(), "searxng") != nullptr && text(body, "searxng") != target.settings.searxng)
        return Errors::response(403, "server.local_only", "only from this computer");
    // what the body does not name is kept
    std::optional<Doc> merged = Doc::parse(net::writeSettings(target.settings, true));

    if (!merged) throw ErrorException(ExternalCode::ApiBadRequest, "settings");
    for (const std::string_view key: KEYS) {
        yyjson_mut_val* value = Doc::member(body.root(), key);

        if (value != nullptr) Doc::set(merged->get(), merged->root(), key, yyjson_mut_val_mut_copy(merged->get(), value));
    }
    const net::Settings after = net::readSettings(merged->write());

    // a paired device lowers the protection only with the right given on this computer
    if (net::lowers(target.settings, after) && !xnote::server::allows(request, xnote::server::Right::Route))
        return Errors::missingRight(xnote::server::Right::Route);
    net::checkChange(target.settings, after, target.level, net::Confirm{Doc::flag(body.root(), "confirm"), Doc::flag(body.root(), "confirmAgain")});
    const std::optional<xnote::storage::Record> record = target.store->get(KIND, ID);

    if (record) (void)target.store->update(KIND, ID, net::writeSettings(after, true), record->rev, author);
    else (void)target.store->create(KIND, ID, net::writeSettings(after, true), author);
    return answer("\"settings\":" + net::writeSettings(after, false));
}

Response xnote::api::NetworkRoutes::check_(const Request& request) const
{
    const Target target = this->target_(request.params.at("b"));
    const Doc body = body_of(request);
    const std::string proxy = this->open_(target, "links", Doc::flag(body.root(), "confirm"));
    const links::Check result = links::check(this->_client, text(body, "url"), proxy);

    return answer(member("status", links::nameOf(result.status)) + ",\"code\":" + std::to_string(result.code) + "," + member("url", result.url)
        + "," + member("archive", result.archive) + ",\"elapsed\":" + std::to_string(result.elapsed));
}

Response xnote::api::NetworkRoutes::reader_(const Request& request) const
{
    const Target target = this->target_(request.params.at("b"));
    const Doc body = body_of(request);
    const std::string proxy = this->open_(target, "links", Doc::flag(body.root(), "confirm"));
    const links::Snapshot snapshot = links::read(this->_client, text(body, "url"), proxy);
    const links::Page& page = snapshot.page;

    return answer(member("url", snapshot.url) + "," + member("sha256", snapshot.sha256) + "," + member("title", page.title) + ","
        + member("description", page.description) + "," + member("site", page.site) + "," + member("html", page.html)
        + ",\"removed\":" + std::to_string(page.removed));
}

Response xnote::api::NetworkRoutes::search_(const Request& request) const
{
    const Target target = this->target_(request.params.at("b"));
    const Doc body = body_of(request);
    search::Request query{search::Tab::Web, text(body, "query"), "", target.settings.searxng};
    const std::string tab = text(body, "tab");

    if (!search::tabOf(tab, query.tab) || query.query.empty() || query.query.size() > 500)
        throw ErrorException(ExternalCode::ApiBadRequest, "tab and a query of 1 to 500 bytes expected");
    query.proxy = this->open_(target, tab, Doc::flag(body.root(), "confirm"));
    const std::vector<search::Result> results = search::search(this->_client, query);
    std::string out = "[";

    for (std::size_t i = 0; i < results.size(); ++i)
        out += (i > 0 ? "," : "") + result_of(results[i], i);
    return answer("\"results\":" + out + "]");
}

Response xnote::api::NetworkRoutes::tools_(const Request& request) const
{
    (void)this->target_(request.params.at("b"));
    std::string tools = "[";
    std::vector<std::string> lookups;

    for (const osint::ToolStatus& tool: this->_tools.detect())
        tools += (tools.size() > 1 ? ",{" : "{") + member("id", tool.id) + "," + member("path", tool.path)
            + ",\"installed\":" + (tool.path.empty() ? "false" : "true") + ",\"proxy\":" + (tool.proxy ? "true" : "false") + "}";
    for (const std::string_view name: osint::lookupNames())
        lookups.emplace_back(name);
    return answer("\"tools\":" + tools + "],\"lookups\":" + strings(lookups));
}

Response xnote::api::NetworkRoutes::run_(const Request& request) const
{
    const Target target = this->target_(request.params.at("b"));
    const Doc body = body_of(request);
    osint::LookupRequest run{text(body, "tool"), text(body, "seedType"), text(body, "seed"), "", "", {}};
    const bool external = !osint::isLookup(run.tool); // a program of this computer
    const bool offline = run.tool == "libphonenumber"; // nothing is sent: no route, no confirmation

    // losing the right also stops a tool which runs
    if (external) run.stopped = [&request]() {return !xnote::server::allows(request, xnote::server::Right::Tools);};
    if (run.stopped && run.stopped()) return Errors::missingRight(xnote::server::Right::Tools);
    if (!offline) run.proxy = this->open_(target, run.tool, Doc::flag(body.root(), "confirm"));
    if (run.tool == "hibp") run.key = target.settings.hibpKey;
    osint::Answer result;

    try {
        result = external ? this->_tools.run(run) : osint::lookup(this->_client, run);
    } catch (const utils::exception::IException&) {
        if (run.stopped && run.stopped()) return Errors::missingRight(xnote::server::Right::Tools);
        throw;
    }
    return answer(member("tool", result.tool) + "," + member("seedType", result.seedType) + "," + member("seed", result.seed)
        + ",\"rows\":" + rows_of(result.rows) + "," + member("raw", result.raw) + "," + member("fingerprint", result.fingerprint));
}
