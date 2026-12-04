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
    #include <unordered_map> // std::unordered_map
    #include <functional>    // std::function
    #include <cstdint>       // std::uint8_t, std::uint16_t
    #include <string>        // std::string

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
    std::string body;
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
};

//----------------------------------------------------------------//
/* TYPEDEF */

using Handler = std::function<xnote::server::Response(const xnote::server::Request&)>;

} // namespace end
#endif /* SERVERTYPE_H */
