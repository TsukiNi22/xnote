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
##  @file Tunnel.hpp

File Description:
##  The sealed tunnel: one POST carries one API request of a paired device, one event stream carries the events
\**************************************************************/

#ifndef TUNNEL_H
    #define TUNNEL_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>   // _cold, _hot, _nodiscard
    #include "../ServerType.hpp" // xnote::server::Request, Response, ServerConfig
    #include "Pairing.hpp"       // xnote::server::e2e::Pairing
    #include <string_view>       // std::string_view
    #include <functional>        // std::function
    #include <optional>          // std::optional
    #include <cstddef>           // std::size_t
    #include <string>            // std::string

namespace xnote::server::e2e { // namespace start
//----------------------------------------------------------------//
/* TYPEDEF */

using Dispatch = std::function<xnote::server::Response(xnote::server::Request&)>;
using Sealer = std::function<std::optional<std::string>(const std::string_view chunk)>; // a frame of the stream sealed; nothing: the device is revoked

//----------------------------------------------------------------//
/* DEFINE */

constexpr std::size_t TUNNEL_BODY = 16 << 20; // bytes of a sealed request or answer (base64 adds a third)

//----------------------------------------------------------------//
/* CLASS */

// No socket here: tested on its own. The frames are bytes, the HTTP layer does the base64.
class Tunnel {
    private:
        xnote::server::e2e::Pairing& _pairing;
        xnote::server::ServerConfig _config;
        xnote::server::e2e::Dispatch _dispatch;

        // ---------- Pre-Function -------- //
        _hot _nodiscard std::shared_ptr<xnote::server::e2e::Link> link_(const std::string_view id) const; // ServerUnknownDevice

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard std::string exchange(const std::string_view id, const std::string_view wire) const; // the sealed answer; ServerUnknownDevice, ServerBadFrame (not authentic, replayed)
        _cold _nodiscard xnote::server::e2e::Sealer openEvents(const std::string_view id, const std::string_view wire) const; // same errors: the proof is a sealed frame

        // ------------ Operator ---------- //
        Tunnel& operator=(const Tunnel& other) = delete;
        Tunnel& operator=(Tunnel&& other) = delete;

        // ---------- Constructor --------- //
        Tunnel(xnote::server::e2e::Pairing& pairing, const xnote::server::ServerConfig& config, xnote::server::e2e::Dispatch dispatch);

        Tunnel(const Tunnel& other) = delete;
        Tunnel(Tunnel&& other) = delete;

        // ----------- Destructor --------- //
        ~Tunnel() = default;
};

} // namespace end
#endif /* TUNNEL_H */
