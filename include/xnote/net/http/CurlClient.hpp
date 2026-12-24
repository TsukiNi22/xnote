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
##  @file CurlClient.hpp

File Description:
##  HTTP client on libcurl: no cookie, no environment proxy, no local address without permission
\**************************************************************/

#ifndef CURLCLIENT_H
    #define CURLCLIENT_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include "xnote/net/http/IClient.hpp" // xnote::net::http::IClient
    #include <chrono>                     // std::chrono::steady_clock
    #include <string>                     // std::string
    #include <mutex>                      // std::mutex
    #include <map>                        // std::map

namespace xnote::net::http { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class CurlClient final: public xnote::net::http::IClient {
    private:
        mutable std::mutex _mutex;
        mutable std::map<std::string, std::chrono::steady_clock::time_point> _last; // by host

        // ---------- Pre-Function -------- //
        _cold void wait_(const std::string& host, const std::chrono::milliseconds spacing) const;

    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard xnote::net::http::Reply send(const xnote::net::http::Call& call, const std::string& proxy) const override;

        // ------------ Operator ---------- //
        CurlClient& operator=(const CurlClient& other) = delete;
        CurlClient& operator=(CurlClient&& other) = delete;

        // ---------- Constructor --------- //
        CurlClient(); // curl_global_init, once

        CurlClient(const CurlClient& other) = delete;
        CurlClient(CurlClient&& other) = delete;

        // ----------- Destructor --------- //
        ~CurlClient() override = default;
};

} // namespace end
#endif /* CURLCLIENT_H */
