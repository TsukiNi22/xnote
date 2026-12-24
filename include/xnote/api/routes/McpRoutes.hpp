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
##  @file McpRoutes.hpp

File Description:
##  MCP settings, call log and inbox of the API
\**************************************************************/

#ifndef MCPROUTES_H
    #define MCPROUTES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                // _cold, _nodiscard
    #include "../../server/ServerType.hpp"    // xnote::server::Request, Response
    #include "../../server/Router.hpp"        // xnote::server::Router
    #include "../../mcp/NoteTools.hpp"        // xnote::mcp::Scope, Services
    #include "../../mcp/Listener.hpp"         // xnote::mcp::Listener
    #include "../Api.hpp"                     // xnote::api::Api, Publisher
    #include <optional>                       // std::optional
    #include <string>                         // std::string
    #include <mutex>                          // std::mutex

namespace xnote::api { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M10.md. /mcp settings (they start and stop the second listener: off at every launch), the call log
// and the inbox of one base. The tools run the page routes of the router given to install()
class McpRoutes {
    private:
        const xnote::api::Api& _api;
        xnote::server::Router* _router = nullptr;
        xnote::api::Publisher _publisher;
        xnote::mcp::Listener _listener;
        xnote::mcp::Scope _scope; // of the running listener
        mutable std::mutex _lock; // the listener: start, stop, state
        mutable std::mutex _scopeLock; // the scope alone: a call reads it while stop() joins the listener under _lock

        // ---------- Pre-Function -------- //
        _cold _nodiscard std::string state_(void) const; // the body of GET /mcp, under the lock
        _cold _nodiscard std::optional<std::string> serve_(const std::string_view message); // on a thread of the listener
        _cold _nodiscard xnote::server::Response settings_(const xnote::server::Request& request);
        _cold _nodiscard xnote::server::Response update_(const xnote::server::Request& request);
        _cold _nodiscard xnote::server::Response log_(const xnote::server::Request& request);
        _cold _nodiscard xnote::server::Response inbox_(const xnote::server::Request& request);
        _cold _nodiscard xnote::server::Response resolve_(const xnote::server::Request& request); // accept (the write is tagged ai) or refuse

    public:
        // ---------- Pre-Function -------- //
        _cold void install(xnote::server::Router& router); // adds the routes; the object and the router outlive the listener
        _cold void stop(void) noexcept; // the listener is closed (wipe, end of the app)

        // ------------ Function ---------- //
        /* setter */
        _cold inline void setPublisher(xnote::api::Publisher publisher) {this->_publisher = std::move(publisher);}; // event mcp, after each call

        // ------------ Operator ---------- //
        McpRoutes& operator=(const McpRoutes& other) = delete;
        McpRoutes& operator=(McpRoutes&& other) = delete;

        // ---------- Constructor --------- //
        McpRoutes(const xnote::api::Api& api): _api{api} { /* Nothing */ }; // the api outlives the routes

        McpRoutes(const McpRoutes& other) = delete;
        McpRoutes(McpRoutes&& other) = delete;

        // ----------- Destructor --------- //
        ~McpRoutes() noexcept; // stop
};

} // namespace end
#endif /* MCPROUTES_H */
