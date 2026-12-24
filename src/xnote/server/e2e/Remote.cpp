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
##  @file Remote.cpp

File Description:
##  Listener of the server mode: checks, pairing routes, tunnel route, sealed event stream
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/server/e2e/Remote.hpp"
#include "xnote/api/wire/Errors.hpp"
#include "xnote/api/wire/Json.hpp"
#include "xnote/core/json/Doc.hpp"
#include <string_view>
#include <functional>
#include <httplib.h>
#include <algorithm>
#include <optional>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <chrono>
#include <memory>
#include <string>

/* ------------------------------- helpers ------------------------------- */

namespace {

constexpr std::size_t STREAMS = xnote::server::e2e::DEVICE_MAX; // one per device
constexpr std::size_t WORKERS = STREAMS + 8;
constexpr std::size_t PAIR_BODY = 4 << 10;
constexpr std::size_t NAME_LIMIT = 256; // bytes of the name a device gives: it is part of the key exchange
constexpr std::size_t SEALED_BODY = (xnote::server::e2e::TUNNEL_BODY / 3 + 1) * 4 + 1024; // base64 of a full tunnel body, in its JSON
const std::chrono::seconds HEARTBEAT(15);
const std::chrono::milliseconds SLICE(1000);

void reply(httplib::Response& res, const xnote::server::Response& response)
{
    res.status = response.status;
    for (const auto &[name, value]: response.headers)
        res.set_header(name, value);
    if (!response.body.empty()) res.set_content(response.body, response.contentType);
}

bool refuse(httplib::Response& res, const int status, const std::string_view code, const std::string_view message)
{
    reply(res, xnote::api::Errors::response(status, code, message));
    return false;
}

// a member of a JSON body, base64 decoded; empty = absent or not base64
std::string bytes_of(yyjson_mut_val* root, const std::string_view key)
{
    return xnote::server::e2e::from_base64(xnote::json::Doc::text(root, key).value_or("")).value_or("");
}

xnote::json::Doc body_of(const httplib::Request& req)
{
    std::optional<xnote::json::Doc> doc = xnote::json::Doc::parse(req.body);

    if (!doc) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "a JSON object is expected");
    return std::move(*doc);
}

xnote::server::Response json(const std::string& body)
{
    xnote::server::Response response;

    response.body = body;
    return response;
}

// every error of a route as its JSON answer
void guard(httplib::Response& res, const std::function<xnote::server::Response(void)>& route)
{
    try {
        reply(res, route());
    } catch (...) {
        reply(res, xnote::api::Errors::fromCurrent());
    }
}

xnote::server::Response pair_start(xnote::server::e2e::Pairing& pairing, const httplib::Request& req)
{
    const xnote::json::Doc doc = body_of(req);
    const std::string sid = bytes_of(doc.root(), "sid");
    const std::string share = bytes_of(doc.root(), "share");
    const std::string_view name = xnote::json::Doc::text(doc.root(), "name").value_or("");
    xnote::server::e2e::Point point;

    if (share.size() != point.size() || name.size() > NAME_LIMIT) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "pairing");
    std::copy(share.begin(), share.end(), point.begin());

    const xnote::server::e2e::Offer offer = pairing.start(sid, point, name);

    return json("{\"id\":" + xnote::api::Json::escape(offer.id) + ",\"share\":\"" + xnote::server::e2e::to_base64(xnote::server::e2e::as_text(offer.share))
        + "\",\"tag\":\"" + xnote::server::e2e::to_base64(offer.tag) + "\"}");
}

xnote::server::Response pair_finish(xnote::server::e2e::Pairing& pairing, const httplib::Request& req)
{
    const xnote::json::Doc doc = body_of(req);
    xnote::server::Response response;

    pairing.finish(xnote::json::Doc::text(doc.root(), "id").value_or(""), bytes_of(doc.root(), "tag"));
    response.status = 204;
    return response;
}

xnote::server::Response exchange(const xnote::server::e2e::Tunnel& tunnel, const httplib::Request& req)
{
    const xnote::json::Doc doc = body_of(req);
    const std::string answer = tunnel.exchange(xnote::json::Doc::text(doc.root(), "d").value_or(""), bytes_of(doc.root(), "e2e"));

    return json("{\"e2e\":\"" + xnote::server::e2e::to_base64(answer) + "\"}");
}

// the events of the hub, each one sealed for this device
void stream(xnote::server::EventHub& hub, const xnote::server::e2e::Tunnel& tunnel, const httplib::Request& req, httplib::Response& res)
{
    const xnote::server::e2e::Sealer sealer = tunnel.openEvents(req.get_param_value("d"), xnote::server::e2e::from_base64(req.get_param_value("s")).value_or(""));
    const std::shared_ptr<xnote::server::EventStream> events = hub.subscribe();
    const std::function<bool(void)> closed = req.is_connection_closed;

    if (!events) {
        reply(res, xnote::api::Errors::response(503, "server.too_many_streams", "too many open event streams"));
        return;
    }
    res.set_header("X-Accel-Buffering", "no");
    res.set_chunked_content_provider("text/event-stream", [events, closed, sealer, last = std::chrono::steady_clock::now(), first = true](const std::size_t offset, httplib::DataSink& sink) mutable {
        std::string out;

        (void)offset;
        if (first) {
            first = false;
            out = ": ready\nretry: 3000\n\n";
            return sink.write(out.data(), out.size());
        }
        if (!events->wait(SLICE, out)) {
            sink.done();
            return true;
        }
        if (out.empty()) {
            if (closed()) return false;
            if (std::chrono::steady_clock::now() - last < HEARTBEAT) return true;
            out = "event: heartbeat\ndata: {}\n\n";
        }
        last = std::chrono::steady_clock::now();

        const std::optional<std::string> frame = sealer(out);

        if (!frame) { // revoked
            sink.done();
            return true;
        }
        return sink.write(frame->data(), frame->size());
    }, [&hub, events](const bool success) {
        (void)success;
        hub.unsubscribe(events);
    });
}

} // namespace

/* ------------------------------- Remote -------------------------------- */

xnote::server::e2e::Remote::Remote(const xnote::server::ServerConfig& config, xnote::server::e2e::Dispatch dispatch)
: _tunnel{_pairing, config, std::move(dispatch)}, _hub{STREAMS}
{
    /* Nothing */
}

xnote::server::e2e::Remote::~Remote() noexcept
{
    this->stop();
}

bool xnote::server::e2e::Remote::check_(const httplib::Request& req, httplib::Response& res) const
{
    const std::string host = this->_address + ":" + std::to_string(this->_port);

    if (req.get_header_value("Host") != host) return refuse(res, 403, "server.bad_host", "this Host is not served");
    if (req.method == "GET" && req.path == "/neutral") {
        res.status = 200;
        res.set_header("Clear-Site-Data", "\"cache\", \"storage\"");
        res.set_content(xnote::server::NEUTRAL_PAGE, "text/html; charset=utf-8");
        return false;
    }
    if (req.method != "GET" && req.method != "POST") return refuse(res, 405, "server.method_not_allowed", "method not allowed");
    if (this->_revoked) return refuse(res, 401, "server.unauthorized", "the session is over");
    if (req.method == "GET") {
        if (req.path == "/api" || (req.path.starts_with("/api/") && req.path != "/api/v1/e2e/events")) return refuse(res, 401, "server.pairing_required", "pair this device first");
        return true;
    }
    const std::size_t limit = req.path == "/api/v1/e2e" ? SEALED_BODY : PAIR_BODY;
    const std::string text = req.get_header_value("Content-Length");
    std::size_t length = 0;

    if (req.path != "/api/v1/e2e" && req.path != "/api/v1/pair/start" && req.path != "/api/v1/pair/finish") return refuse(res, 401, "server.pairing_required", "pair this device first");
    if (req.get_header_value("Origin") != "http://" + host) return refuse(res, 403, "server.bad_origin", "this Origin is not served");
    if (req.has_header("Transfer-Encoding") || std::from_chars(text.data(), text.data() + text.size(), length).ptr != text.data() + text.size() || text.empty())
        return refuse(res, 400, "api.bad_request", "Content-Length is required");
    if (length > limit) return refuse(res, 413, "server.payload_too_large", "the request body is too large");
    if (req.get_header_value("Content-Type") != "application/json") return refuse(res, 415, "server.unsupported_media", "the body must be application/json");
    return true;
}

void xnote::server::e2e::Remote::routes_(void)
{
    httplib::Server& http = *this->_http;

    http.Post("/api/v1/pair/start", [this](const httplib::Request& req, httplib::Response& res) {
        guard(res, [this, &req]() {return pair_start(this->_pairing, req);});
    });
    http.Post("/api/v1/pair/finish", [this](const httplib::Request& req, httplib::Response& res) {
        guard(res, [this, &req]() {return pair_finish(this->_pairing, req);});
    });
    http.Post("/api/v1/e2e", [this](const httplib::Request& req, httplib::Response& res) {
        guard(res, [this, &req]() {return exchange(this->_tunnel, req);});
    });
    http.Get("/api/v1/e2e/events", [this](const httplib::Request& req, httplib::Response& res) {
        try {
            stream(this->_hub, this->_tunnel, req, res);
        } catch (...) {
            reply(res, xnote::api::Errors::fromCurrent());
        }
    });
    http.Get(".*", [this](const httplib::Request& req, httplib::Response& res) {
        guard(res, [this, &req]() {
            xnote::server::Request request; // the path only: an unpaired device reaches nothing but the files of the page

            request.path = req.target.substr(0, req.target.find('?'));
            if (!this->_assets) return xnote::api::Errors::response(404, "server.not_found", "not found");
            return this->_assets(request);
        });
    });
}

void xnote::server::e2e::Remote::start(const std::string& address, const std::uint16_t port)
{
    int bound = 0;

    this->stop();
    this->_http = std::make_unique<httplib::Server>();

    httplib::Server& http = *this->_http;

    http.new_task_queue = []() {return new httplib::ThreadPool(WORKERS);};
    http.set_payload_max_length(SEALED_BODY);
    http.set_read_timeout(10, 0);
    http.set_write_timeout(10, 0);
    http.set_tcp_nodelay(true);
    http.set_socket_options([](socket_t sock) { // never SO_REUSEPORT: another process could share the port
        #ifdef _WIN32
            httplib::set_socket_opt(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1);
        #else
            httplib::set_socket_opt(sock, SOL_SOCKET, SO_REUSEADDR, 1);
        #endif
    });
    http.set_pre_routing_handler([this](const httplib::Request& req, httplib::Response& res) {
        return this->check_(req, res) ? httplib::Server::HandlerResponse::Unhandled : httplib::Server::HandlerResponse::Handled;
    });
    http.set_post_routing_handler([](const httplib::Request& req, httplib::Response& res) {
        (void)req;
        if (!res.has_header("Content-Security-Policy")) res.set_header("Content-Security-Policy", xnote::server::CONTENT_POLICY);
        res.set_header("X-Content-Type-Options", "nosniff");
        res.set_header("X-Frame-Options", "DENY");
        res.set_header("Referrer-Policy", "no-referrer");
        res.set_header("Cross-Origin-Opener-Policy", "same-origin");
        res.set_header("Cross-Origin-Resource-Policy", "same-origin");
        if (!res.has_header("Cache-Control")) res.set_header("Cache-Control", "no-store");
    });
    this->routes_();
    if (port == 0) bound = http.bind_to_any_port(address);
    else bound = http.bind_to_port(address, port) ? port : -1;
    if (bound <= 0) {
        this->_http.reset();
        throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerBind, "host: " + address + " port: " + std::to_string(port));
    }
    this->_address = address;
    this->_port = static_cast<std::uint16_t>(bound);
    this->_hub.open();
    this->_pairing.renew();
    this->_thread = std::jthread([this]() {this->_http->listen_after_bind();});
    http.wait_until_ready();
}

void xnote::server::e2e::Remote::stop(void) noexcept
{
    this->_hub.close(); // the streams end first: their threads would hold the stop
    if (this->_http) this->_http->stop();
    if (this->_thread.joinable()) this->_thread.join();
    this->_http.reset();
    this->_pairing.clear();
    this->_address.clear();
    this->_port = 0;
}

void xnote::server::e2e::Remote::revoke(void) noexcept
{
    this->_revoked = true;
    this->_hub.close(); // the event `wipe` is drained first, then each stream ends
}

std::string xnote::server::e2e::Remote::getUrl(void) const
{
    if (this->_port == 0) return {};
    return "http://" + this->_address + ":" + std::to_string(this->_port) + "/";
}
