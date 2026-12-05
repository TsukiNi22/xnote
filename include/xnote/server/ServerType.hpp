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

// Independent of the HTTP library: the api handlers are tested without a socket
struct Request {
    xnote::server::Method method = xnote::server::Method::Get;
    std::string path; // without the query string, ex: /api/v1/b/main/pages/01J...
    std::unordered_map<std::string, std::string> params; // {name} parts of the matched route
    std::unordered_map<std::string, std::string> query; // ?key=value (decoded)
    std::unordered_map<std::string, std::string> headers; // names in lower case
    std::string body; // empty for the routes of a secret body (secret below)
    std::shared_ptr<xnote::crypto::SecureBuffer> secret; // POST /api/v1/bases and POST /api/v1/bases/{b}/unlock: the raw body, streamed straight in (no std::string copy); nullptr elsewhere
};

struct Response {
    int status = 200;
    std::string contentType = "application/json";
    std::unordered_map<std::string, std::string> headers;
    std::string body;
};

struct ServerConfig {
    std::string host = "127.0.0.1"; // loopback only until the server mode (milestone M10)
    std::uint16_t port = 0; // 0 = random free port
    std::size_t maxBody = 8 << 20; // bytes of a request body (413 above; blobs get their own route)
    std::size_t maxSecretBody = 16 << 10; // bytes of a body streamed into Request::secret (413 above)
    std::size_t workers = 8; // handler threads: the SSE streams hold some of them
    std::size_t maxStreams = 3; // open /events streams at once (503 above)
    std::chrono::seconds ticketTtl = std::chrono::seconds(30); // life of a launch ticket
};

//----------------------------------------------------------------//
/* TYPEDEF */

using Handler = std::function<xnote::server::Response(const xnote::server::Request&)>;

} // namespace end
#endif /* SERVERTYPE_H */
