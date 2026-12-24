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
##  @file IClient.hpp

File Description:
##  One HTTP request and its answer, behind an interface (libcurl, or a fake in the tests)
\**************************************************************/

#ifndef ICLIENT_H
    #define ICLIENT_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include <cstddef>         // std::size_t
    #include <chrono>          // std::chrono
    #include <string>          // std::string
    #include <vector>          // std::vector

namespace xnote::net::http { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct Call {
    std::string url;
    std::vector<std::string> headers; // "Name: value"
    std::chrono::seconds timeout{30};
    std::size_t maxBytes = 4 << 20; // the body is cut there
    bool head = false;
    bool allowLocal = false; // the SearXNG instance of the user only
    std::chrono::milliseconds spacing{0}; // between two requests to the same host
};

struct Reply {
    long status = 0;
    std::string url; // after the redirects
    std::string contentType;
    std::string body;
    int redirects = 0;
    std::chrono::milliseconds elapsed{0};
    bool truncated = false;
};

//----------------------------------------------------------------//
/* CLASS */

class IClient {
    public:
        // ---------- Pre-Function -------- //
        // proxy: socks5h://host:port, empty = direct. Redirects followed (5 at most), each hop checked
        // NetInvalidUrl, NetBlockedAddress, NetRequestFailed
        _cold _nodiscard virtual xnote::net::http::Reply send(const xnote::net::http::Call& call, const std::string& proxy) const = 0;

        // ------------ Operator ---------- //
        IClient& operator=(const IClient& other) = delete;
        IClient& operator=(IClient&& other) = delete;

        // ---------- Constructor --------- //
        IClient() = default;

        IClient(const IClient& other) = delete;
        IClient(IClient&& other) = delete;

        // ----------- Destructor --------- //
        virtual ~IClient() = default;
};

} // namespace end
#endif /* ICLIENT_H */
