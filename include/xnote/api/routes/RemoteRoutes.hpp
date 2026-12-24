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
##  @file RemoteRoutes.hpp

File Description:
##  Server mode of the settings and the paired devices: GET, PUT /server, GET /devices, DELETE /devices/{d}
\**************************************************************/

#ifndef REMOTEROUTES_H
    #define REMOTEROUTES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _cold, _nodiscard
    #include "../../server/ServerType.hpp"  // xnote::server::Request, Response
    #include "../../server/e2e/Remote.hpp"  // xnote::server::e2e::Remote
    #include "../../server/Router.hpp"      // xnote::server::Router
    #include <cstdint>                      // std::uint16_t
    #include <string>                       // std::string
    #include <mutex>                        // std::mutex

namespace xnote::api { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M10.md. Only the loopback interface turns the server mode on or off and reads the code; a paired
// device can list the devices and revoke one
class RemoteRoutes {
    private:
        xnote::server::e2e::Remote& _remote;
        std::string _mode = "off"; // off, lan, tailscale, other
        mutable std::mutex _lock; // the listener: start, stop, state

        // ---------- Pre-Function -------- //
        _cold _nodiscard std::string state_(const bool local) const; // the body of GET /server, under the lock
        _cold void apply_(const std::string& mode, const std::string& host, const std::uint16_t port); // under the lock
        _cold _nodiscard xnote::server::Response settings_(const xnote::server::Request& request);
        _cold _nodiscard xnote::server::Response update_(const xnote::server::Request& request);
        _cold _nodiscard xnote::server::Response devices_(const xnote::server::Request& request);
        _cold _nodiscard xnote::server::Response rights_(const xnote::server::Request& request); // of one device, from this computer only
        _cold _nodiscard xnote::server::Response revoke_(const xnote::server::Request& request);

    public:
        // ---------- Pre-Function -------- //
        _cold void install(xnote::server::Router& router);
        _cold void enable(const std::string& mode, const std::string& host = {}, const std::uint16_t port = 0); // "off" stops; ServerNoAddress, ServerBind, ApiBadRequest (unknown mode or address)

        // ------------ Operator ---------- //
        RemoteRoutes& operator=(const RemoteRoutes& other) = delete;
        RemoteRoutes& operator=(RemoteRoutes&& other) = delete;

        // ---------- Constructor --------- //
        RemoteRoutes(xnote::server::e2e::Remote& remote): _remote{remote} { /* Nothing */ }; // the listener outlives the routes

        RemoteRoutes(const RemoteRoutes& other) = delete;
        RemoteRoutes(RemoteRoutes&& other) = delete;

        // ----------- Destructor --------- //
        ~RemoteRoutes() = default;
};

} // namespace end
#endif /* REMOTEROUTES_H */
