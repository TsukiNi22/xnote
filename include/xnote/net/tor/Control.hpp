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
##  @file Control.hpp

File Description:
##  The control port of Tor: replies, bootstrap state, SOCKS port
\**************************************************************/

#ifndef CONTROL_H
    #define CONTROL_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include <string_view>     // std::string_view
    #include <optional>        // std::optional
    #include <cstdint>         // std::uint16_t
    #include <string>          // std::string

namespace xnote::net::tor { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard std::optional<std::uint16_t> portOf(const std::string_view text, const std::string_view marker); // port of the loopback address after `marker`

_cold _nodiscard int progress(const std::string_view reply); // status/bootstrap-phase, 0 when absent
_cold _nodiscard std::optional<bool> ended(const std::string_view reply); // true: 250 OK, false: an error, empty: more to read

//----------------------------------------------------------------//
/* FUNCTION */

// ----------- Function ----------- //
_cold _nodiscard inline std::optional<std::uint16_t> controlPort(const std::string_view file) {return xnote::net::tor::portOf(file, "PORT=");};                  // of ControlPortWriteToFile
_cold _nodiscard inline std::optional<std::uint16_t> socksPort(const std::string_view reply)  {return xnote::net::tor::portOf(reply, "net/listeners/socks=");}; // of GETINFO

} // namespace end
#endif /* CONTROL_H */
