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
##  @file ServerType.hpp

File Description:
##  Types of the server: method, request, response, handler, configuration
\**************************************************************/

#ifndef SERVERTYPE_H
    #define SERVERTYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include "../crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include <unordered_map>              // std::unordered_map
    #include <functional>                 // std::function
    #include <cstddef>                    // std::size_t
    #include <cstdint>                    // std::uint8_t, std::uint16_t
    #include <memory>                     // std::shared_ptr
    #include <chrono>                     // std::chrono::seconds
    #include <string>                     // std::string
    #include <span>                       // std::span

namespace xnote::server { // namespace start
//----------------------------------------------------------------//
/* ENUM */

enum class Method: std::uint8_t {
    Get,
    Post,
    Put,
    Patch,
    Delete,
};

//----------------------------------------------------------------//
/* STRUCT */

// What a paired device does only when the user allowed it on this computer (audit/SECURITY.md)
enum class Right {
    Tools, // run external tools and install jobs on this computer
    Route // lower the protection of the network route and sources of a base
};

struct Rights { // none by default
    bool tools = false;
    bool route = false;
};

// Independent of the HTTP library: the api handlers are tested without a socket
struct Request {
    xnote::server::Method method = xnote::server::Method::Get;
    std::string path; // without the query string, ex: /api/v1/b/main/pages/01J...
    std::unordered_map<std::string, std::string> params; // {name} parts of the matched route
    std::unordered_map<std::string, std::string> query; // ?key=value (decoded)
    std::unordered_map<std::string, std::string> headers; // names in lower case
    std::string body; // empty for the routes of a secret body (secret below)
    std::function<void(const std::function<void(const std::span<const std::uint8_t> bytes)>& consumer)> stream; // POST /api/v1/b/{b}/blobs only: reads the body piece by piece into the consumer (cpp-httplib ContentReader; an exception of the consumer stops the read and is thrown again here); Request::body stays empty; empty elsewhere
    bool ai = false; // made by an MCP tool, never set from the network: its writes are tagged `ai` in the history
    bool remote = false; // came through the sealed tunnel of a paired device
    std::function<bool(const xnote::server::Right right)> granted; // of that device, read live: empty refuses
    std::shared_ptr<xnote::crypto::SecureBuffer> secret; // POST /api/v1/bases and POST /api/v1/bases/{b}/unlock: the raw body, streamed straight in (no std::string copy); nullptr elsewhere
};

// The one check of the device rights: everything is allowed to this computer itself
inline bool allows(const xnote::server::Request& request, const xnote::server::Right right)
{
    return !request.remote || (request.granted && request.granted(right));
}

// A body that is not built in memory (GET /api/v1/b/{b}/blobs/{id}): the server answers with a content provider of `length` bytes
// (Content-Length) and cpp-httplib applies the Range header, 206 and 416 itself; `read` is called for each window and gives
// its bytes to the sink in order (an exception ends the connection: the client sees a short body). Status 200 and the
// headers (ETag, Content-Disposition...) are the handler's; If-Range is honoured against the ETag header only
struct Source {
    std::uint64_t length = 0;
    std::function<void(const std::uint64_t offset, const std::uint64_t count, const std::function<void(const std::span<const std::uint8_t> bytes)>& sink)> read;
};

struct Response {
    int status = 200;
    std::string contentType = "application/json";
    std::unordered_map<std::string, std::string> headers;
    std::string body;
    std::shared_ptr<xnote::server::Source> source; // set: body stays empty, the bytes come from it
};

struct ServerConfig {
    std::string host = "127.0.0.1"; // loopback only: the server mode has its own listener (server/e2e)
    std::uint16_t port = 0; // 0 = random free port
    std::size_t maxBody = 8 << 20; // bytes of a request body (413 above; blobs get their own route)
    std::uint64_t maxBlobBody = 4ULL << 30; // bytes of the body of POST /api/v1/b/{b}/blobs (413 above); httplib's own limit is raised to it, the other routes keep maxBody through Content-Length (a chunked body is refused there)
    std::size_t maxSecretBody = 16 << 10; // bytes of a body streamed into Request::secret (413 above)
    std::size_t maxImportBody = 256 << 20; // bytes of a file to import, streamed into Request::secret
    std::size_t workers = 8; // handler threads: the SSE streams hold some of them
    std::size_t maxStreams = 3; // open /events streams at once (503 above)
    std::chrono::seconds ticketTtl = std::chrono::seconds(30); // life of a launch ticket
};

//----------------------------------------------------------------//
/* DEFINE */

// Shared by the loopback listener and the one of the server mode
inline constexpr const char* CONTENT_POLICY = "default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data: blob:; font-src 'self'; connect-src 'self'; media-src 'self' blob:; object-src 'none'; base-uri 'none'; form-action 'self'; frame-ancestors 'none'";
inline constexpr const char* NEUTRAL_PAGE = "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"color-scheme\" content=\"light dark\"><title>&#8203;</title></head><body></body></html>\n"; // what a wiped page becomes
inline constexpr const char* BLOB_UPLOAD = R"(/api/v1/b/[^/]+/blobs)"; // POST: a raw body of up to maxBlobBody bytes, streamed to the blob service
inline constexpr const char* SECRET_ROUTES = R"(/api/v1/(bases(/[^/]+/unlock)?|install|vault/generate|b/[^/]+/export|import/(inspect|run)|migration/run))"; // POST bodies holding a passphrase: only ever in a SecureBuffer

//----------------------------------------------------------------//
/* TYPEDEF */

using Handler = std::function<xnote::server::Response(const xnote::server::Request&)>;

} // namespace end
#endif /* SERVERTYPE_H */
