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
##  @file Route.hpp

File Description:
##  Route of the requests (Tor, SOCKS, direct), its settings and its confirmations
\**************************************************************/

#ifndef ROUTE_H
    #define ROUTE_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include <string_view>     // std::string_view
    #include <string>          // std::string
    #include <vector>          // std::vector

namespace xnote::net { // namespace start
//----------------------------------------------------------------//
/* ENUM, STRUCT */

enum class Route {
    Tor, // the default on every base and every source
    Socks, // the SOCKS5 proxy of the user
    Direct
};

// The "Sources & network" settings of one base, stored in it (kind "network", id "sources")
struct Settings {
    xnote::net::Route route = xnote::net::Route::Tor;
    std::string socks; // socks5h://host:port
    std::string searxng; // address of the SearXNG instance of the user
    std::string hibpKey; // HIBP key of the user: in the base, never in a log or a URL
    bool scripts = false; // scripts of the viewed pages
    bool lookups = false; // a sensitive base: lookups and web search stay off until enabled
    std::vector<std::string> disabled; // sources and tools turned off
};

struct Confirm {
    bool first = false;
    bool again = false; // the "Validate" dialog of a sensitive or encrypted base
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard std::string_view nameOf(const xnote::net::Route route);
_cold _nodiscard xnote::net::Settings readSettings(const std::string_view json); // defaults for what is absent or wrong
_cold _nodiscard std::string writeSettings(const xnote::net::Settings& settings, const bool keys); // keys false: hibpKey as a flag
// level: encrypted (1) + sensitive (2). Throws NetConfirmationRequired when the change needs confirmations it lacks
_cold void checkChange(const xnote::net::Settings& before, const xnote::net::Settings& after, const int level, const xnote::net::Confirm& confirm);
// true when `after` protects less than `before`: a less private route, another SOCKS5 address, scripts or lookups
// turned on, a source turned on again. What a paired device needs the right for
_cold _nodiscard bool lowers(const xnote::net::Settings& before, const xnote::net::Settings& after);
// Before every request: NetDisabled (sensitive base not enabled), NetConfirmationRequired (direct run of a protected base)
_cold void checkRun(const xnote::net::Settings& settings, const int level, const xnote::net::Confirm& confirm);

} // namespace end
#endif /* ROUTE_H */
