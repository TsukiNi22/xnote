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
    #include "Router.hpp"      // xnote::server::Router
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
        std::unique_ptr<httplib::Server> _http; // cpp-httplib stays out of the headers
        std::uint16_t _port = 0; // bound port, 0 = not started
        std::jthread _thread;

    public:
        // ---------- Pre-Function -------- //
        _cold void start(void); // bind host:port (0 = random), then serve on its own threads
        _cold void stop(void) noexcept;
        _cold _nodiscard std::string getLaunchUrl(void) const; // http://127.0.0.1:<port>/?ticket=<single use ticket>

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline xnote::server::Router& getRouter(void) {return this->_router;};
        _cold _nodiscard inline std::uint16_t getPort(void) const      {return this->_port;};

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
