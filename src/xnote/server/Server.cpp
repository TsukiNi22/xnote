/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file Server.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/SecureBuffer.hpp"
#include "xnote/server/wire/Errors.hpp"
#include "xnote/server/Listen.hpp"
#include "xnote/server/Server.hpp"
#include <string_view>
#include <functional>
#include <httplib.h>
#include <exception>
#include <stdexcept>
#include <algorithm>
#include <optional>
#include <charconv>
#include <utility>
#include <cstddef>
#include <cstdint>
#include <chrono>
#include <memory>
#include <string>
#include <regex>
#include <span>

/* ------------------------------- helpers ------------------------------- */

namespace {

const char* const ALLOWED_METHODS = "GET, POST, PUT, PATCH, DELETE";
const std::chrono::seconds HEARTBEAT(15); // a comment frame when nothing else was sent: proxies and browsers keep the stream
const std::chrono::milliseconds SLICE(1000); // the stream checks its connection and the stop at this pace
const char* const HASH_UPLOAD = "/api/v1/vault/hash"; // POST: a raw body to hash, a non simple content type as the others
constexpr std::string_view IMPORT_ROUTES = "/api/v1/import/"; // POST: a JSON line then the bytes of the file, its own limit
constexpr std::size_t MAX_HASH_BODY = 64ULL << 20;
constexpr std::size_t STACK_SCRUB = 32 << 10; // bytes of stack zeroed after a secret body was read (httplib reads into a 16 KiB stack buffer)

// The reader of httplib copies each chunk through a stack buffer of its own frame (CPPHTTPLIB_RECV_BUFSIZ, 16 KiB), dead once
// the reader returns: a deeper frame of zeros, called right after, overwrites it. Volatile: the stores are never elided
_noinline void scrub_stack(void) noexcept
{
    volatile unsigned char area[STACK_SCRUB];

    for (std::size_t i = 0; i < STACK_SCRUB; ++i)
        area[i] = 0;
    (void)area[0];
}

std::string lower(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](const unsigned char c) {return static_cast<char>(std::tolower(c));});
    return text;
}

// the media type of a Content-Type header: "application/json; charset=utf-8" -> "application/json"
std::string media_type(const std::string& header)
{
    std::string type = lower(header.substr(0, header.find(';')));
    const std::size_t first = type.find_first_not_of(" \t");
    const std::size_t last = type.find_last_not_of(" \t");

    if (first == std::string::npos) return {};
    return type.substr(first, last - first + 1);
}

bool is_blob_upload(const httplib::Request& req)
{
    static const std::regex pattern(xnote::server::BLOB_UPLOAD);

    return req.method == "POST" && std::regex_match(req.path, pattern);
}

// req given: the answer may carry a source (If-Range is checked against its ETag)
void reply(httplib::Response& res, const xnote::server::Response& response, const httplib::Request* req = nullptr)
{
    res.status = response.status;
    for (const auto &[name, value]: response.headers)
        res.set_header(name, value);
    if (response.source && response.status == 200) {
        const std::shared_ptr<xnote::server::Source> source = response.source;

        if (req != nullptr && req->has_header("If-Range")) {
            const auto etag = response.headers.find("ETag");

            if (etag == response.headers.end() || etag->second != req->get_header_value("If-Range")) const_cast<httplib::Request*>(req)->ranges.clear(); // no strong validator that matches: the whole file
        }
        res.status = -1; // httplib picks 200 or 206 (and 416) from the Range header
        res.set_content_provider(source->length, response.contentType, [source](const std::size_t offset, const std::size_t length, httplib::DataSink& sink) {
            try {
                source->read(offset, length, [&sink](const std::span<const std::uint8_t> bytes) {
                    if (!sink.write(reinterpret_cast<const char*>(bytes.data()), bytes.size())) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "the client left");
                });
                return true;
            } catch (...) {
                return false; // the connection ends: bytes already sent were authenticated, none are made up
            }
        });
        return;
    }
    if (!response.body.empty()) res.set_content(response.body, response.contentType);
}

xnote::server::Request convert(const httplib::Request& req)
{
    xnote::server::Request request;
    const std::string& target = req.target; // raw: the router decodes each segment once, never a %2F as a separator

    if (req.method == "POST") request.method = xnote::server::Method::Post;
    else if (req.method == "PUT") request.method = xnote::server::Method::Put;
    else if (req.method == "PATCH") request.method = xnote::server::Method::Patch;
    else if (req.method == "DELETE") request.method = xnote::server::Method::Delete;
    request.path = target.substr(0, target.find('?'));
    for (const auto &[name, value]: req.params)
        request.query.emplace(name, value); // the first value of a repeated key wins
    for (const auto &[name, value]: req.headers)
        request.headers.emplace(lower(name), value);
    request.body = req.body;
    return request;
}

// false = refuse: res is filled
bool refuse(httplib::Response& res, const int status, const std::string_view code, const std::string_view message)
{
    reply(res, xnote::server::Errors::response(status, code, message));
    return false;
}

// POST /handoff of a second launch (core/Handoff): its own token instead of the cookie, one effect (raise the window), no data back
bool handoff(const std::function<std::optional<std::pair<std::string, bool>>(const std::string_view)>& handler, const httplib::Request& req, httplib::Response& res)
{
    const std::optional<std::pair<std::string, bool>> answer = handler(req.get_header_value("X-Xnote-Handoff"));

    if (!answer.has_value()) return refuse(res, 403, "server.unauthorized", "the handoff token is not valid");
    res.status = 204;
    res.set_header("X-Xnote-Proof", answer->first);
    res.set_header("X-Xnote-Focused", answer->second ? "1" : "0");
    return false;
}

// The upload of a blob: raw bytes, its own limit; the content type is checked by the blob service (sniffed). true = go on
bool check_blob(const xnote::server::ServerConfig& config, const httplib::Request& req, httplib::Response& res)
{
    if (!req.has_header("Content-Length")) return refuse(res, 400, "api.bad_request", "Content-Length is required");
    const std::string text = req.get_header_value("Content-Length");
    std::uint64_t length = 0;
    const std::from_chars_result result = std::from_chars(text.data(), text.data() + text.size(), length);

    if (result.ec != std::errc() || result.ptr != text.data() + text.size()) return refuse(res, 400, "api.bad_request", "invalid Content-Length");
    if (req.has_header("Transfer-Encoding")) return refuse(res, 400, "api.bad_request", "Content-Length is required");
    if (length > config.maxBlobBody) return refuse(res, 413, "storage.blob_too_large", "the blob is over 4 GiB");
    return true;
}

// The body of every other request: its length, the limit of its route, its content type. true = go on
bool check_body(const xnote::server::ServerConfig& config, const bool mutating, const httplib::Request& req, httplib::Response& res)
{
    if (mutating && req.has_header("Transfer-Encoding")) return refuse(res, 400, "api.bad_request", "Content-Length is required"); // httplib's own limit is the blob one: a body without a length would not stop at maxBody
    if (req.has_header("Content-Length")) {
        const std::string text = req.get_header_value("Content-Length");
        std::size_t length = 0;
        const std::from_chars_result result = std::from_chars(text.data(), text.data() + text.size(), length);

        if (result.ec != std::errc() || result.ptr != text.data() + text.size()) return refuse(res, 400, "api.bad_request", "invalid Content-Length");
        const bool imported = req.path.starts_with(IMPORT_ROUTES);
        const bool hashed = imported || req.path == HASH_UPLOAD; // raw bytes (Vault hash tab, import), their own limit
        const std::size_t limit = imported ? config.maxImportBody : hashed ? MAX_HASH_BODY : config.maxBody;

        if (length > limit) return refuse(res, 413, "server.payload_too_large", "the request body is too large");
        if (length > 0 && req.method != "GET" && req.method != "DELETE" && media_type(req.get_header_value("Content-Type")) != (hashed ? "application/octet-stream" : "application/json"))
            return refuse(res, 415, "server.unsupported_media", "the body must be application/json");
    } else if (req.has_header("Transfer-Encoding") && req.method != "GET" && req.method != "DELETE" && media_type(req.get_header_value("Content-Type")) != "application/json") {
        return refuse(res, 415, "server.unsupported_media", "the body must be application/json");
    }
    return true;
}

// every check before the routing: Host, method, ticket, session, Origin, body limits. true = go on
bool check(xnote::server::Access& access, const xnote::server::ServerConfig& config, const std::function<std::optional<std::pair<std::string, bool>>(const std::string_view)>& handoffHandler, const httplib::Request& req, httplib::Response& res)
{
    const bool mutating = req.method == "POST" || req.method == "PUT" || req.method == "PATCH" || req.method == "DELETE";
    const bool known = mutating || req.method == "GET";

    if (!access.hostAllowed(req.get_header_value("Host"))) return refuse(res, 403, "server.bad_host", "this Host is not served");
    if (req.method == "GET" && req.path == "/neutral") { // after a wipe: blank, without cookie, and the browser drops its cache and storage
        res.status = 200;
        res.set_header("Cache-Control", "no-store");
        res.set_header("Clear-Site-Data", "\"cache\", \"storage\"");
        res.set_content(xnote::server::NEUTRAL_PAGE, "text/html; charset=utf-8");
        return false;
    }
    if (!known) {
        res.set_header("Allow", ALLOWED_METHODS);
        return refuse(res, 405, "server.method_not_allowed", "method not allowed");
    }
    if (handoffHandler && req.method == "POST" && req.path == "/handoff") return handoff(handoffHandler, req, res);
    if (req.method == "GET" && req.path == "/" && req.has_param("ticket")) { // the launch url: a cookie and back to /
        const std::optional<std::string> session = access.redeem(req.get_param_value("ticket"));

        if (!session) return refuse(res, 403, "server.bad_ticket", "the launch ticket is not valid");
        res.status = 302;
        res.set_header("Location", "/");
        res.set_header("Set-Cookie", access.cookie(*session));
        return false;
    }
    if (!access.hasSession(req.get_header_value("Cookie"))) return refuse(res, 401, "server.unauthorized", "open the launch url first");
    if (req.has_header("Origin")) {
        if (!access.originAllowed(req.get_header_value("Origin"))) return refuse(res, 403, "server.bad_origin", "this Origin is not served");
    } else if (mutating) return refuse(res, 403, "server.bad_origin", "an Origin header is required");
    if (req.has_header("Sec-Fetch-Site")) { // a browser says where the request comes from: same-site (another local port) is not us
        const std::string site = lower(req.get_header_value("Sec-Fetch-Site"));

        if (site != "same-origin" && site != "none") return refuse(res, 403, "server.bad_origin", "cross-site request");
    }
    if (is_blob_upload(req)) return check_blob(config, req, res);
    return check_body(config, mutating, req, res);
}

// GET /api/v1/events: text/event-stream until the client leaves or the server stops
void stream(xnote::server::EventHub& hub, const httplib::Request& req, httplib::Response& res)
{
    const std::shared_ptr<xnote::server::EventStream> events = hub.subscribe();
    const std::function<bool(void)> closed = req.is_connection_closed;

    if (!events) {
        reply(res, xnote::server::Errors::response(503, "server.too_many_streams", "too many open event streams"));
        return;
    }
    res.set_header("Cache-Control", "no-store");
    res.set_header("X-Accel-Buffering", "no");
    res.set_chunked_content_provider("text/event-stream", [events, closed, last = std::chrono::steady_clock::now(), first = true](const std::size_t offset, httplib::DataSink& sink) mutable {
        std::string out;

        (void)offset;
        if (first) { // the headers leave at once, the client knows the stream is open
            first = false;
            out = ": ready\nretry: 3000\n\n";
            return sink.write(out.data(), out.size());
        }
        if (!events->wait(SLICE, out)) { // closed and drained: the server stops
            sink.done();
            return true;
        }
        if (out.empty()) {
            if (closed()) return false; // the client left: the slot is freed
            if (std::chrono::steady_clock::now() - last < HEARTBEAT) return true;
            out = "event: heartbeat\ndata: {}\n\n";
        }
        last = std::chrono::steady_clock::now();
        return sink.write(out.data(), out.size());
    }, [&hub, events](const bool success) {
        (void)success;
        hub.unsubscribe(events);
    });
}

// The threads, the limits and the socket of the transport
void tune(httplib::Server& http, const xnote::server::ServerConfig& config)
{
    const std::size_t workers = config.workers;

    http.new_task_queue = [workers]() {return new httplib::ThreadPool(workers);};
    http.set_payload_max_length(static_cast<std::size_t>(std::max<std::uint64_t>(config.maxBody, config.maxBlobBody)));
    http.set_read_timeout(10, 0);
    http.set_write_timeout(10, 0);
    http.set_tcp_nodelay(true);
    http.set_socket_options([](socket_t sock) {
        // never SO_REUSEPORT (the httplib default): another process of the user could share the port and read the requests
        httplib::set_socket_opt(sock, SOL_SOCKET, xnote::server::listen_option(), 1);
    });
}

// What every answer carries (the security headers), and the answers to httplib's own refusals and exceptions
void set_answers(httplib::Server& http)
{
    http.set_post_routing_handler([](const httplib::Request& req, httplib::Response& res) {
        (void)req;
        if (!res.has_header("Content-Security-Policy")) res.set_header("Content-Security-Policy", xnote::server::CONTENT_POLICY); // a blob answer sets a stricter one
        res.set_header("X-Content-Type-Options", "nosniff");
        res.set_header("X-Frame-Options", "DENY");
        res.set_header("Referrer-Policy", "no-referrer");
        res.set_header("Cross-Origin-Opener-Policy", "same-origin");
        res.set_header("Cross-Origin-Resource-Policy", "same-origin");
        if (!res.has_header("Cache-Control")) res.set_header("Cache-Control", "no-store");
    });
    http.set_error_handler([](const httplib::Request& req, httplib::Response& res) { // httplib's own refusals (limits, bad syntax)
        (void)req;
        if (!res.body.empty()) return;
        if (res.status == 413) reply(res, xnote::server::Errors::response(413, "server.payload_too_large", "the request body is too large"));
        else if (res.status == 416) reply(res, xnote::server::Errors::response(416, "storage.blob_range", "the range is outside the blob"));
        else if (res.status < 500) reply(res, xnote::server::Errors::response(res.status, "api.bad_request", "the request cannot be served"));
        else reply(res, xnote::server::Errors::response(res.status, "server.internal", "internal error"));
    });
    http.set_exception_handler([](const httplib::Request& req, httplib::Response& res, std::exception_ptr error) {
        (void)req;
        try {
            std::rethrow_exception(error);
        } catch (...) {
            reply(res, xnote::server::Errors::fromCurrent());
        }
    });
}

// The port bound (the asked one, or a random one for 0), 0 or less when it cannot be
int bind_port(httplib::Server& http, const xnote::server::ServerConfig& config)
{
    if (config.port == 0) return http.bind_to_any_port(config.host);
    return http.bind_to_port(config.host, config.port) ? config.port : -1;
}

} // namespace

/* ------------------------------- Server -------------------------------- */

xnote::server::Server::Server(const xnote::server::ServerConfig& config)
: _config{config}, _access{config.ticketTtl}, _hub{config.maxStreams}
{
    /* Nothing */
}

xnote::server::Server::~Server() noexcept
{
    this->stop();
}

void xnote::server::Server::publish(const std::string_view type, const std::string_view json)
{
    this->_hub.publish(type, json);
    if (this->_mirror) this->_mirror(type, json);
}

xnote::server::Response xnote::server::Server::serve_(xnote::server::Request& request) const
{
    try {
        if (this->_observer) this->_observer(request);
        if (this->_fallback && request.method == xnote::server::Method::Get && request.path != "/api" && !request.path.starts_with("/api/"))
            return this->_fallback(request);
        return this->_router.dispatch(request);
    } catch (...) {
        return xnote::server::Errors::fromCurrent();
    }
}

// The upload of a blob: the body goes piece by piece to the handler (Request::stream), never whole in memory
void xnote::server::Server::routeBlobUpload_(void)
{
    this->_http->Post(xnote::server::BLOB_UPLOAD, [this](const httplib::Request& req, httplib::Response& res, const httplib::ContentReader& reader) {
        xnote::server::Request request = convert(req);

        request.stream = [&reader](const std::function<void(const std::span<const std::uint8_t> bytes)>& consumer) {
            std::exception_ptr failure;
            const bool read = reader([&consumer, &failure](const char* data, const std::size_t size) {
                try {
                    consumer(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(data), size));
                    return true;
                } catch (...) {
                    failure = std::current_exception();
                    return false;
                }
            });

            if (failure) std::rethrow_exception(failure);
            if (!read) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "the request body could not be read");
        };
        const xnote::server::Response response = this->serve_(request);

        reply(res, response);
        if (response.status >= 400) res.set_header("Connection", "close"); // the body may be half read: the connection is not reused
    });
}

// Registered before the generic POST: httplib tries the routes with a content reader first, req.body stays empty for them
void xnote::server::Server::routeSecrets_(void)
{
    this->_http->Post(xnote::server::SECRET_ROUTES, [this](const httplib::Request& req, httplib::Response& res, const httplib::ContentReader& reader) {
        const std::shared_ptr<xnote::crypto::SecureBuffer> secret = std::make_shared<xnote::crypto::SecureBuffer>();
        const bool imported = req.path.starts_with(IMPORT_ROUTES);
        const std::size_t limit = imported ? this->_config.maxImportBody : this->_config.maxSecretBody;
        bool tooLarge = false;
        bool read = false;

        // no move to bigger pages while reading: one copy only (the length of an import is checked against the limit before)
        secret->reserve(imported ? std::min<std::size_t>(req.get_header_value_u64("Content-Length"), limit) : limit);
        read = reader([&secret, &tooLarge, limit](const char* data, const std::size_t size) {
            if (secret->size() + size > limit) {
                tooLarge = true;
                return false;
            }
            secret->append(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(data), size));
            return true;
        });
        scrub_stack();
        if (tooLarge) {
            reply(res, xnote::server::Errors::response(413, "server.payload_too_large", "the request body is too large"));
            return;
        }
        if (!read) {
            reply(res, xnote::server::Errors::response(400, "api.bad_request", "the request body could not be read"));
            return;
        }
        xnote::server::Request request = convert(req);

        request.secret = secret;
        reply(res, this->serve_(request));
    });
}

void xnote::server::Server::routeRequests_(void)
{
    httplib::Server& http = *this->_http;

    for (const std::string method: {"GET", "POST", "PUT", "PATCH", "DELETE"}) {
        const httplib::Server::Handler handler = [this](const httplib::Request& req, httplib::Response& res) {
            xnote::server::Request request = convert(req);

            reply(res, this->serve_(request), &req);
        };

        if (method == "GET") http.Get(".*", handler);
        else if (method == "POST") http.Post(".*", handler);
        else if (method == "PUT") http.Put(".*", handler);
        else if (method == "PATCH") http.Patch(".*", handler);
        else http.Delete(".*", handler);
    }
}

void xnote::server::Server::start(void)
{
    if (this->_http) return; // already serving
    if (this->_config.host != "127.0.0.1")
        throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerNotLoopback, "host: " + this->_config.host);
    this->_http = std::make_unique<httplib::Server>();

    httplib::Server& http = *this->_http;

    tune(http, this->_config);
    http.set_pre_routing_handler([this](const httplib::Request& req, httplib::Response& res) {
        return check(this->_access, this->_config, this->_handoff, req, res) ? httplib::Server::HandlerResponse::Unhandled : httplib::Server::HandlerResponse::Handled;
    });
    set_answers(http);
    http.Get("/api/v1/events", [this](const httplib::Request& req, httplib::Response& res) {
        stream(this->_hub, req, res);
    });
    this->routeBlobUpload_();
    this->routeSecrets_();
    this->routeRequests_(); // last: the catch-all patterns

    const int port = bind_port(http, this->_config);

    if (port <= 0) {
        this->_http.reset();
        throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerBind, "host: " + this->_config.host + " port: " + std::to_string(this->_config.port));
    }
    this->_port = static_cast<std::uint16_t>(port);
    this->_access.bind(this->_port);
    this->_hub.open();
    this->_thread = std::jthread([this]() {this->_http->listen_after_bind();});
    http.wait_until_ready();
}

void xnote::server::Server::stop(void) noexcept
{
    this->_hub.close(); // the streams end first: their threads would hold the stop
    if (this->_http) this->_http->stop();
    if (this->_thread.joinable()) this->_thread.join();
    this->_http.reset();
    this->_port = 0;
}

void xnote::server::Server::revoke(void) noexcept
{
    this->_access.revoke();
    this->_hub.close(); // what was published (the event `wipe`) is drained first, then each stream ends
}

std::string xnote::server::Server::getLaunchUrl(void) const
{
    if (this->_port == 0) throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerNotStarted);
    return "http://127.0.0.1:" + std::to_string(this->_port) + "/?ticket=" + this->_access.issueTicket();
}
