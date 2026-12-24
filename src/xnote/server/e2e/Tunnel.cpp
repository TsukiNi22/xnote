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
##  @file Tunnel.cpp

File Description:
##  Opens a sealed request, gives it to the router as the loopback socket would, seals the answer
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/server/wire/Errors.hpp"
#include "xnote/server/e2e/Tunnel.hpp"
#include "xnote/server/wire/Json.hpp"
#include "xnote/core/json/Doc.hpp"
#include <openssl/crypto.h>
#include <string_view>
#include <optional>
#include <charconv>
#include <utility>
#include <cstddef>
#include <cstdint>
#include <chrono>
#include <memory>
#include <string>
#include <regex>
#include <mutex>
#include <span>

/* ------------------------------- helpers ------------------------------- */

namespace {

// A request head, read before the body; the head holds no secret
struct Head {
    std::uint64_t sequence = 0;
    std::string method;
    std::string target;
    std::string match; // If-Match
    std::string type; // Content-Type
};

[[noreturn]] void bad(const char* what)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerBadFrame, what);
}

Head read_head(const std::string_view text)
{
    std::optional<xnote::json::Doc> doc = xnote::json::Doc::parse(text);
    Head head;

    if (!doc) bad("request head");

    yyjson_mut_val* root = doc->root();
    yyjson_mut_val* headers = xnote::json::Doc::member(root, "headers");

    head.sequence = yyjson_mut_get_uint(xnote::json::Doc::member(root, "seq"));
    head.method = xnote::json::Doc::text(root, "method").value_or("");
    head.target = xnote::json::Doc::text(root, "path").value_or("");
    if (headers != nullptr && yyjson_mut_is_obj(headers)) {
        head.match = xnote::json::Doc::text(headers, "if-match").value_or("");
        head.type = xnote::json::Doc::text(headers, "content-type").value_or("");
    }
    return head;
}

std::string decode(const std::string_view text)
{
    std::string out;

    for (std::size_t i = 0; i < text.size(); ++i) {
        unsigned int value = 0;

        if (text[i] == '+') out += ' ';
        else if (text[i] == '%' && i + 2 < text.size() && std::from_chars(text.data() + i + 1, text.data() + i + 3, value, 16).ptr == text.data() + i + 3) {
            out += static_cast<char>(value);
            i += 2;
        } else out += text[i];
    }
    return out;
}

// the path as the socket layer would give it: raw, the query decoded apart
xnote::server::Request request_of(const Head& head)
{
    xnote::server::Request request;
    const std::size_t mark = head.target.find('?');

    if (head.method == "GET") request.method = xnote::server::Method::Get;
    else if (head.method == "POST") request.method = xnote::server::Method::Post;
    else if (head.method == "PUT") request.method = xnote::server::Method::Put;
    else if (head.method == "PATCH") request.method = xnote::server::Method::Patch;
    else if (head.method == "DELETE") request.method = xnote::server::Method::Delete;
    else bad("method");
    request.path = head.target.substr(0, mark);
    for (const char c: head.target)
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) bad("path");
    // the pairing and the tunnel itself are not reachable from inside
    if (!request.path.starts_with("/api/v1/") || request.path.starts_with("/api/v1/pair/") || request.path == "/api/v1/e2e" || request.path.starts_with("/api/v1/e2e/")) bad("path");
    for (std::size_t from = mark; from != std::string::npos; from = head.target.find('&', from + 1)) {
        const std::size_t end = head.target.find('&', from + 1);
        const std::string_view item = std::string_view(head.target).substr(from + 1, end == std::string::npos ? std::string_view::npos : end - from - 1);
        const std::size_t equal = item.find('=');

        if (!item.empty()) request.query.emplace(decode(item.substr(0, equal)), equal == std::string_view::npos ? std::string() : decode(item.substr(equal + 1)));
    }
    if (!head.match.empty()) request.headers.emplace("if-match", head.match);
    if (!head.type.empty()) request.headers.emplace("content-type", head.type);
    request.remote = true;
    return request;
}

// never a device, whatever its rights: the scan of the folders of this computer, the rights themselves, the links of the
// other devices and the MCP server with its token
bool host_only(const xnote::server::Request& request, const std::string_view device)
{
    if (request.path == "/api/v1/mcp") return true; // even read: it holds the token
    if (request.method == xnote::server::Method::Get) return false;
    if (request.path.starts_with("/api/v1/devices/")) return request.method != xnote::server::Method::Delete || request.path != "/api/v1/devices/" + std::string(device);
    return request.path == "/api/v1/bases/scan";
}

// the install wizard and the launch of what it wrote act on this computer: the right to run tools
bool runs_job(const xnote::server::Request& request)
{
    if (request.method == xnote::server::Method::Get) return false;
    return request.path.starts_with("/api/v1/install") || request.path.starts_with("/api/v1/jobs/");
}

xnote::server::Response too_large(void)
{
    return xnote::server::Errors::response(413, "server.payload_too_large", "too large for the server mode");
}

// head line then the bytes; a streamed body is read whole, up to the limit of the tunnel
std::string flatten(const xnote::server::Response& response)
{
    std::string body = response.body;

    if (response.source && response.status == 200) {
        if (response.source->length > xnote::server::e2e::TUNNEL_BODY) return flatten(too_large());
        body.reserve(response.source->length);
        response.source->read(0, response.source->length, [&body](const std::span<const std::uint8_t> bytes) {
            body.append(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        });
    }
    std::string out = "{\"status\":" + std::to_string(response.status) + ",\"type\":" + xnote::server::Json::escape(response.contentType) + ",\"headers\":{";
    bool first = true;

    for (const auto &[name, value]: response.headers) {
        if (!first) out += ',';
        first = false;
        out += xnote::server::Json::escape(name) + ":" + xnote::server::Json::escape(value);
    }
    out += "}}\n";
    out += body;
    OPENSSL_cleanse(body.data(), body.size());
    return out;
}

} // namespace

/* ------------------------------- Tunnel -------------------------------- */

xnote::server::e2e::Tunnel::Tunnel(xnote::server::e2e::Pairing& pairing, const xnote::server::ServerConfig& config, xnote::server::e2e::Dispatch dispatch)
: _pairing{pairing}, _config{config}, _dispatch{std::move(dispatch)}
{
    /* Nothing */
}

std::shared_ptr<xnote::server::e2e::Link> xnote::server::e2e::Tunnel::link_(const std::string_view id) const
{
    std::shared_ptr<xnote::server::e2e::Link> link = this->_pairing.find(id);

    if (!link) throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerUnknownDevice);
    return link;
}

std::string xnote::server::e2e::Tunnel::exchange(const std::string_view id, const std::string_view wire) const
{
    static const std::regex upload(xnote::server::BLOB_UPLOAD);
    static const std::regex secrets(xnote::server::SECRET_ROUTES);
    const std::shared_ptr<xnote::server::e2e::Link> link = this->link_(id);
    const std::optional<xnote::crypto::SecureBuffer> plain = xnote::server::e2e::open(link->keys.receive.span(), "xnote req\n" + std::string(id), wire);

    if (!plain) bad("not authentic");

    const std::string_view text = xnote::server::e2e::as_text(plain->span());
    const std::size_t line = text.find('\n');

    if (line == std::string_view::npos) bad("request head");

    const Head head = read_head(text.substr(0, line));
    const std::string_view body = text.substr(line + 1);

    { // each frame once
        const std::lock_guard<std::mutex> lock(link->lock);

        if (!link->replay.accept(head.sequence)) bad("replayed");
        link->device.seen = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    }
    xnote::server::Request request = request_of(head);

    request.granted = [&pairing = this->_pairing, link](const xnote::server::Right right) {return pairing.allows(link, right);};

    const bool post = request.method == xnote::server::Method::Post;
    const bool secret = post && std::regex_match(request.path, secrets);
    const bool imported = request.path.starts_with("/api/v1/import/");
    const std::size_t limit = imported ? this->_config.maxImportBody : secret ? this->_config.maxSecretBody : this->_config.maxBody;
    xnote::server::Response response;

    if (host_only(request, link->device.id)) {
        response = xnote::server::Errors::response(403, "server.local_only", "only from this computer");
    } else if (runs_job(request) && !xnote::server::allows(request, xnote::server::Right::Tools)) {
        response = xnote::server::Errors::missingRight(xnote::server::Right::Tools);
    } else if (post && std::regex_match(request.path, upload)) {
        request.stream = [body](const std::function<void(const std::span<const std::uint8_t> bytes)>& consumer) {
            consumer(xnote::server::e2e::as_bytes(body));
        };
        response = this->_dispatch(request);
    } else if (body.size() > limit) {
        response = too_large();
    } else {
        if (secret) request.secret = std::make_shared<xnote::crypto::SecureBuffer>(xnote::crypto::SecureBuffer::from(xnote::server::e2e::as_bytes(body)));
        else request.body = body;
        response = this->_dispatch(request);
    }
    std::string answer = flatten(response);

    if (answer.size() > xnote::server::e2e::TUNNEL_BODY) answer = flatten(too_large());

    std::string sealed = xnote::server::e2e::seal(link->keys.send.span(), "xnote res\n" + std::string(id) + "\n" + std::to_string(head.sequence), answer);

    OPENSSL_cleanse(answer.data(), answer.size());
    return sealed;
}

xnote::server::e2e::Sealer xnote::server::e2e::Tunnel::openEvents(const std::string_view id, const std::string_view wire) const
{
    const std::shared_ptr<xnote::server::e2e::Link> link = this->link_(id);
    const std::optional<xnote::crypto::SecureBuffer> plain = xnote::server::e2e::open(link->keys.receive.span(), "xnote events\n" + std::string(id), wire);

    if (!plain) bad("not authentic");

    const Head head = read_head(xnote::server::e2e::as_text(plain->span()));

    {
        const std::lock_guard<std::mutex> lock(link->lock);

        if (!link->replay.accept(head.sequence)) bad("replayed");
    }
    const std::string aad = "xnote event\n" + std::string(id) + "\n" + std::to_string(head.sequence) + "\n"; // a frame belongs to this stream, at this place

    return [link, aad, &pairing = this->_pairing, count = std::uint64_t{0}](const std::string_view chunk) mutable -> std::optional<std::string> {
        if (pairing.find(link->device.id) != link) return std::nullopt;
        return "data: " + xnote::server::e2e::to_base64(xnote::server::e2e::seal(link->keys.send.span(), aad + std::to_string(count++), chunk)) + "\n\n";
    };
}
