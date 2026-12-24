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
##  @file Server.hpp

File Description:
##  Local HTTP server: loopback socket, launch ticket, cookie, routes
\**************************************************************/

#ifndef SERVER_H
    #define SERVER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include "ServerType.hpp"  // xnote::server::ServerConfig
    #include "EventHub.hpp"    // xnote::server::EventHub
    #include "Router.hpp"      // xnote::server::Router
    #include "Access.hpp"      // xnote::server::Access
    #include <string_view>     // std::string_view
    #include <functional>      // std::function
    #include <optional>        // std::optional
    #include <utility>         // std::move, std::pair
    #include <cstdint>         // std::uint16_t
    #include <memory>          // std::unique_ptr
    #include <string>          // std::string
    #include <thread>          // std::jthread

//----------------------------------------------------------------//
/* PROTOTYPE */

namespace httplib { // namespace start
class Server;
} // namespace end

namespace xnote::server { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class Server {
    private:
        xnote::server::ServerConfig _config;
        xnote::server::Router _router;
        mutable xnote::server::Access _access; // locked inside: a launch url can be asked from a const reference
        xnote::server::EventHub _hub;
        xnote::server::Handler _fallback; // GET outside /api: the assets (empty = 404)
        std::function<std::optional<std::pair<std::string, bool>>(const std::string_view)> _handoff; // POST /handoff: the token in, the proof and "window raised" out (none: wrong token)
        std::function<void(const xnote::server::Request&)> _observer; // sees every routed request before its handler (the guard's idle deadline)
        std::function<void(const std::string_view, const std::string_view)> _mirror; // every published event, for the server mode
        std::unique_ptr<httplib::Server> _http; // cpp-httplib stays out of the headers
        std::uint16_t _port = 0; // bound port, 0 = not started
        std::jthread _thread;

        // ---------- Pre-Function -------- //
        _hot _nodiscard xnote::server::Response serve_(xnote::server::Request& request) const; // fallback or router, every error as a JSON response
        _cold void routeBlobUpload_(void); // start: the POST of a blob, streamed
        _cold void routeSecrets_(void); // start: the POSTs with a secret body, read into a SecureBuffer
        _cold void routeRequests_(void); // start: every other request, one catch-all route per method

    public:
        // ---------- Pre-Function -------- //
        _cold void start(void); // loopback only (ServerNotLoopback), bind host:port (0 = random, ServerBind), then serve on its own threads
        _cold void stop(void) noexcept; // closes the event streams, ends the threads; start can be called again
        _cold _nodiscard std::string getLaunchUrl(void) const; // http://127.0.0.1:<port>/?ticket=<single use ticket> (ServerNotStarted)
        _cold void revoke(void) noexcept; // after a wipe: every session cookie and the ticket dropped, the event streams closed (drained first); 401 until the next launch
        _hot void publish(const std::string_view type, const std::string_view json); // SSE frame to every /events subscriber (and the mirror), from any thread

        // ------------ Function ---------- //
        /* requests */
        _hot _nodiscard inline xnote::server::Response handle(xnote::server::Request& request) const {return this->serve_(request);}; // a request that did not come from this socket: same observer, fallback and router

        /* getter */
        _cold _nodiscard inline xnote::server::Router& getRouter(void) {return this->_router;};
        _cold _nodiscard inline std::uint16_t getPort(void) const      {return this->_port;};

        /* setter */
        _cold inline void setFallback(xnote::server::Handler fallback)                                                           {this->_fallback = std::move(fallback);}; // before start: not thread safe
        _cold inline void setHandoff(std::function<std::optional<std::pair<std::string, bool>>(const std::string_view)> handoff) {this->_handoff = std::move(handoff);}; // before start: the second launch of the same install (core/Handoff); no cookie, its own token
        _cold inline void setMirror(std::function<void(const std::string_view, const std::string_view)> mirror)                  {this->_mirror = std::move(mirror);}; // before start: not thread safe
        _cold inline void setObserver(std::function<void(const xnote::server::Request&)> observer)                               {this->_observer = std::move(observer);}; // before start: not thread safe; must not throw

        // ------------ Operator ---------- //
        Server& operator=(const Server& other) = delete;
        Server& operator=(Server&& other) = delete;

        // ---------- Constructor --------- //
        Server(const xnote::server::ServerConfig& config = {}); // nothing bound yet

        Server(const Server& other) = delete;
        Server(Server&& other) = delete;

        // ----------- Destructor --------- //
        ~Server() noexcept; // stop
};

} // namespace end
#endif /* SERVER_H */
