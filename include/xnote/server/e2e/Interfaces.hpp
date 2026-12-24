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
##  @file Interfaces.hpp

File Description:
##  The addresses of this computer the server mode may listen on: private LAN, Tailscale
\**************************************************************/

#ifndef INTERFACES_H
    #define INTERFACES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <cstdint>         // std::uint8_t, std::uint32_t
    #include <string>          // std::string
    #include <vector>          // std::vector

namespace xnote::server::e2e { // namespace start
//----------------------------------------------------------------//
/* ENUM */

enum class Reach: std::uint8_t {
    Lan,
    Tailscale,
};

//----------------------------------------------------------------//
/* FUNCTION */

// IPv4 addresses of the interfaces that are up, without loopback, containers and virtual bridges (one file per system)
_cold _nodiscard std::vector<std::string> local_addresses(const xnote::server::e2e::Reach reach);

// ip in host order. Lan: 10/8, 172.16/12, 192.168/16. Tailscale: its CGNAT range 100.64/10
_cold _nodiscard inline bool in_reach(const xnote::server::e2e::Reach reach, const std::uint32_t ip) {return reach == xnote::server::e2e::Reach::Tailscale ? (ip >> 22) == (0x64400000U >> 22) : (ip >> 24) == 10 || (ip >> 20) == 0xAC1U || (ip >> 16) == 0xC0A8U;};

} // namespace end
#endif /* INTERFACES_H */
