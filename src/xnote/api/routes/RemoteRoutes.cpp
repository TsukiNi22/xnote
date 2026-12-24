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
##  @file RemoteRoutes.cpp

File Description:
##  Routes of the server mode
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/api/routes/RemoteRoutes.hpp"
#include "xnote/server/e2e/Interfaces.hpp"
#include "xnote/api/wire/Errors.hpp"
#include "xnote/api/wire/Json.hpp"
#include "xnote/api/wire/Wire.hpp"
#include "xnote/core/json/Doc.hpp"
#include <optional>
#include <cstdint>
#include <string>
#include <vector>
#include <mutex>
#include <regex>

/* ------------------------------- helpers ------------------------------- */

namespace {

[[noreturn]] void bad_request(const char* what)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, what);
}

// only the interface of this computer: not a paired device, not an AI tool
void local_only(const xnote::server::Request& request)
{
    if (request.remote || request.ai) bad_request("only from this computer");
}

std::string list_json(const std::vector<std::string>& values)
{
    std::string out = "[";

    for (const std::string& value: values)
        out += (out.size() > 1 ? "," : "") + xnote::api::Json::escape(value);
    return out + "]";
}

xnote::server::Response ok(const std::string& body)
{
    xnote::server::Response response;

    response.body = body;
    return response;
}

std::string rights_json(const xnote::server::Rights& rights)
{
    return std::string("{\"tools\":") + (rights.tools ? "true" : "false") + ",\"route\":" + (rights.route ? "true" : "false") + "}";
}

// what the body does not name is kept
xnote::server::Rights rights_of(yyjson_mut_val* value, xnote::server::Rights rights)
{
    if (xnote::json::Doc::member(value, "tools") != nullptr) rights.tools = xnote::json::Doc::flag(value, "tools");
    if (xnote::json::Doc::member(value, "route") != nullptr) rights.route = xnote::json::Doc::flag(value, "route");
    return rights;
}

// every error of a route as its JSON answer
xnote::server::Handler guard(xnote::api::RemoteRoutes* self, xnote::server::Response (xnote::api::RemoteRoutes::*route)(const xnote::server::Request&))
{
    return [self, route](const xnote::server::Request& request) {
        try {
            return (self->*route)(request);
        } catch (...) {
            return xnote::api::Errors::fromCurrent();
        }
    };
}

} // namespace

/* ---------------------------- RemoteRoutes ----------------------------- */

void xnote::api::RemoteRoutes::install(xnote::server::Router& router)
{
    router.add(xnote::server::Method::Get, "/api/v1/server", guard(this, &xnote::api::RemoteRoutes::settings_));
    router.add(xnote::server::Method::Put, "/api/v1/server", guard(this, &xnote::api::RemoteRoutes::update_));
    router.add(xnote::server::Method::Get, "/api/v1/devices", guard(this, &xnote::api::RemoteRoutes::devices_));
    router.add(xnote::server::Method::Put, "/api/v1/devices/{d}", guard(this, &xnote::api::RemoteRoutes::rights_));
    router.add(xnote::server::Method::Delete, "/api/v1/devices/{d}", guard(this, &xnote::api::RemoteRoutes::revoke_));
}

void xnote::api::RemoteRoutes::apply_(const std::string& mode, const std::string& host, const std::uint16_t port)
{
    static const std::regex ipv4(R"(((25[0-5]|2[0-4]\d|1?\d?\d)\.){3}(25[0-5]|2[0-4]\d|1?\d?\d))");
    std::string address = host;

    if (mode == "off") {
        this->_remote.stop();
        this->_mode = mode;
        return;
    }
    if (mode == "lan" || mode == "tailscale") {
        const std::vector<std::string> found = xnote::server::e2e::local_addresses(mode == "lan" ? xnote::server::e2e::Reach::Lan : xnote::server::e2e::Reach::Tailscale);

        if (found.empty()) throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerNoAddress, mode);
        address = found.front();
    } else if (mode != "other") bad_request("mode: off, lan, tailscale or other");
    // never every interface at once: the address is named
    if (!std::regex_match(address, ipv4) || address == "0.0.0.0") bad_request("an IPv4 address of this computer is expected");
    this->_mode = "off"; // a failed start leaves nothing listening
    this->_remote.start(address, port);
    this->_mode = mode;
}

void xnote::api::RemoteRoutes::enable(const std::string& mode, const std::string& host, const std::uint16_t port)
{
    const std::lock_guard<std::mutex> lock(this->_lock);

    this->apply_(mode, host, port);
}

std::string xnote::api::RemoteRoutes::state_(const bool local) const
{
    const bool on = this->_remote.getPort() != 0;
    std::string out = std::string("{\"enabled\":") + (on ? "true" : "false") + ",\"mode\":" + xnote::api::Json::escape(on ? this->_mode : "off")
        + ",\"address\":" + (on ? xnote::api::Json::escape(this->_remote.getAddress()) : std::string("null")) + ",\"port\":" + std::to_string(this->_remote.getPort())
        + ",\"url\":" + (on ? xnote::api::Json::escape(this->_remote.getUrl()) : std::string("null"));

    out += ",\"code\":" + (on && local ? xnote::api::Json::escape(this->_remote.getPairing().getCode()) : std::string("null"));
    if (local) out += ",\"next\":" + rights_json(this->_remote.getPairing().getNextRights());
    if (local) out += ",\"available\":{\"lan\":" + list_json(xnote::server::e2e::local_addresses(xnote::server::e2e::Reach::Lan))
        + ",\"tailscale\":" + list_json(xnote::server::e2e::local_addresses(xnote::server::e2e::Reach::Tailscale)) + "}";
    return out + "}";
}

xnote::server::Response xnote::api::RemoteRoutes::settings_(const xnote::server::Request& request)
{
    const std::lock_guard<std::mutex> lock(this->_lock);

    return ok(this->state_(!request.remote && !request.ai));
}

xnote::server::Response xnote::api::RemoteRoutes::update_(const xnote::server::Request& request)
{
    local_only(request);

    const std::optional<xnote::json::Doc> doc = xnote::json::Doc::parse(request.body);

    if (!doc) bad_request("a JSON object is expected");

    yyjson_mut_val* root = doc->root();
    const std::optional<std::string_view> mode = xnote::json::Doc::text(root, "mode");
    const std::uint64_t port = yyjson_mut_get_uint(xnote::json::Doc::member(root, "port"));
    const std::lock_guard<std::mutex> lock(this->_lock);

    if (port > 0xFFFF) bad_request("port");
    yyjson_mut_val* next = xnote::json::Doc::member(root, "next");

    if (next != nullptr) this->_remote.getPairing().setNextRights(rights_of(next, this->_remote.getPairing().getNextRights()));
    if (mode) this->apply_(std::string(*mode), std::string(xnote::json::Doc::text(root, "host").value_or("")), static_cast<std::uint16_t>(port));
    else if (xnote::json::Doc::flag(root, "renew") && this->_remote.getPort() != 0) this->_remote.getPairing().renew();
    return ok(this->state_(true));
}

xnote::server::Response xnote::api::RemoteRoutes::devices_(const xnote::server::Request& request)
{
    std::string out = "{\"devices\":[";
    bool first = true;

    (void)request;
    for (const xnote::server::e2e::Device& device: this->_remote.getPairing().list()) {
        if (!first) out += ',';
        first = false;
        out += "{\"id\":" + xnote::api::Json::escape(device.id) + ",\"name\":" + xnote::api::Json::escape(device.name) + ",\"paired\":" + xnote::api::Json::escape(xnote::api::Wire::iso(device.since * 1000))
            + ",\"seen\":" + xnote::api::Json::escape(xnote::api::Wire::iso(device.seen * 1000)) + ",\"rights\":" + rights_json(device.rights) + "}";
    }
    return ok(out + "]}");
}

xnote::server::Response xnote::api::RemoteRoutes::rights_(const xnote::server::Request& request)
{
    local_only(request);

    const std::optional<xnote::json::Doc> doc = xnote::json::Doc::parse(request.body);

    if (!doc) bad_request("a JSON object is expected");

    const auto found = request.params.find("d");
    xnote::server::Response response;

    if (found != request.params.end()) {
        for (const xnote::server::e2e::Device& device: this->_remote.getPairing().list()) {
            if (device.id != found->second) continue;

            const xnote::server::Rights rights = rights_of(doc->root(), device.rights);

            if (!this->_remote.getPairing().setRights(device.id, rights)) break;
            return ok("{\"rights\":" + rights_json(rights) + "}");
        }
    }
    return xnote::api::Errors::response(404, "server.not_found", "no such device");
}

xnote::server::Response xnote::api::RemoteRoutes::revoke_(const xnote::server::Request& request)
{
    const auto found = request.params.find("d");
    xnote::server::Response response;

    if (found == request.params.end() || !this->_remote.getPairing().remove(found->second))
        return xnote::api::Errors::response(404, "server.not_found", "no such device");
    response.status = 204;
    return response;
}
