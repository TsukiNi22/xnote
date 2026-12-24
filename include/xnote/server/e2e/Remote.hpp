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
##  @file Remote.hpp

File Description:
##  The listener of the server mode: the static page, the pairing and the sealed tunnel, nothing else
\**************************************************************/

#ifndef REMOTE_H
    #define REMOTE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>    // _cold, _hot, _nodiscard
    #include "../ServerType.hpp"  // xnote::server::Handler, ServerConfig
    #include "../EventHub.hpp"    // xnote::server::EventHub
    #include "Pairing.hpp"        // xnote::server::e2e::Pairing
    #include "Tunnel.hpp"         // xnote::server::e2e::Tunnel, Dispatch
    #include <string_view>        // std::string_view
    #include <utility>            // std::move
    #include <cstdint>            // std::uint16_t
    #include <atomic>             // std::atomic
    #include <memory>             // std::unique_ptr
    #include <string>             // std::string
    #include <thread>             // std::jthread

//----------------------------------------------------------------//
/* PROTOTYPE */

namespace httplib { // namespace start
class Server;
struct Request;
struct Response;
} // namespace end

namespace xnote::server::e2e { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// The loopback server is never opened to the network: this second listener is, on one address, and only while asked to
class Remote {
    private:
        xnote::server::e2e::Pairing _pairing;
        xnote::server::e2e::Tunnel _tunnel;
        xnote::server::EventHub _hub;
        xnote::server::Handler _assets; // GET outside /api
        std::unique_ptr<httplib::Server> _http;
        std::string _address; // empty = not listening
        std::uint16_t _port = 0;
        std::atomic<bool> _revoked = false; // after a wipe: nothing more until the next launch
        std::jthread _thread;

        // ---------- Pre-Function -------- //
        _hot _nodiscard bool check_(const httplib::Request& req, httplib::Response& res) const; // true = go on to the routes
        _cold void routes_(void);

    public:
        // ---------- Pre-Function -------- //
        _cold void start(const std::string& address, const std::uint16_t port); // ServerBind; a new code is announced
        _cold void stop(void) noexcept; // the streams end, every device is forgotten
        _cold void revoke(void) noexcept; // after a wipe: 401 for good, the event streams closed (drained first)
        _cold _nodiscard std::string getUrl(void) const; // http://address:port/ ; empty when not listening

        // ------------ Function ---------- //
        /* events */
        _hot inline void publish(const std::string_view type, const std::string_view json) {this->_hub.publish(type, json);};

        /* getter */
        _cold _nodiscard inline xnote::server::e2e::Pairing& getPairing(void) {return this->_pairing;};
        _cold _nodiscard inline const std::string& getAddress(void) const     {return this->_address;};
        _cold _nodiscard inline std::uint16_t getPort(void) const             {return this->_port;};

        /* setter */
        _cold inline void setAssets(xnote::server::Handler assets) {this->_assets = std::move(assets);}; // before start: not thread safe

        // ------------ Operator ---------- //
        Remote& operator=(const Remote& other) = delete;
        Remote& operator=(Remote&& other) = delete;

        // ---------- Constructor --------- //
        Remote(const xnote::server::ServerConfig& config, xnote::server::e2e::Dispatch dispatch); // nothing bound

        Remote(const Remote& other) = delete;
        Remote(Remote&& other) = delete;

        // ----------- Destructor --------- //
        ~Remote() noexcept; // stop
};

} // namespace end
#endif /* REMOTE_H */
