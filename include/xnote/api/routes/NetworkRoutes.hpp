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
##  @file NetworkRoutes.hpp

File Description:
##  Sources and network over the API: settings, links, web search, OSINT runs
\**************************************************************/

#ifndef NETWORKROUTES_H
    #define NETWORKROUTES_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/server/ServerType.hpp" // xnote::server::Request, Response
    #include "xnote/net/http/IClient.hpp"  // xnote::net::http::IClient
    #include "xnote/net/IProxySource.hpp"  // xnote::net::IProxySource
    #include "xnote/server/Router.hpp"     // xnote::server::Router
    #include "xnote/osint/Tools.hpp"       // xnote::osint::IToolRunner
    #include "xnote/net/Route.hpp"         // xnote::net::Settings, Confirm
    #include "xnote/api/Api.hpp"           // xnote::api::Api
    #include <string>                      // std::string

namespace xnote::api { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M9.md. Everything which leaves the computer goes through here: a user action, the route of the base
class NetworkRoutes {
    private:
        // A base allowed to reach the network, with its settings
        struct Target {
            xnote::api::IRecordStore* store = nullptr;
            xnote::net::Settings settings;
            std::string mode;
            int level = 0;
            bool readOnly = false;
        };

        const xnote::api::Api& _api;
        const xnote::net::http::IClient& _client;
        xnote::net::IProxySource& _proxy;
        const xnote::osint::IToolRunner& _tools;

        // ---------- Pre-Function -------- //
        _cold _nodiscard Target target_(const std::string& id) const; // ApiBaseNotFound
        _cold _nodiscard std::string proxy_(const xnote::net::Settings& settings) const; // NetTorUnavailable, NetInvalidUrl
        // Before anything is sent: the rules of the base, then the proxy of its route. NetDisabled, NetConfirmationRequired
        _cold _nodiscard std::string open_(const Target& target, const std::string_view source, const bool confirmed) const;
        _cold _nodiscard xnote::server::Response settings_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response store_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response check_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response reader_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response search_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response tools_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response run_(const xnote::server::Request& request) const;

    public:
        // ---------- Pre-Function -------- //
        _cold void install(xnote::server::Router& router); // adds the routes; the object must outlive the router

        // ------------ Operator ---------- //
        NetworkRoutes& operator=(const NetworkRoutes& other) = delete;
        NetworkRoutes& operator=(NetworkRoutes&& other) = delete;

        // ---------- Constructor --------- //
        NetworkRoutes(const xnote::api::Api& api, const xnote::net::http::IClient& client, xnote::net::IProxySource& proxy, const xnote::osint::IToolRunner& tools):
            _api{api}, _client{client}, _proxy{proxy}, _tools{tools} {}; // all of them outlive the routes

        NetworkRoutes(const NetworkRoutes& other) = delete;
        NetworkRoutes(NetworkRoutes&& other) = delete;

        // ----------- Destructor --------- //
        ~NetworkRoutes() = default;
};

} // namespace end

#endif /* NETWORKROUTES_H */
