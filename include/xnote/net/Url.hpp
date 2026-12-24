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
##  @file Url.hpp

File Description:
##  URLs of the outside world: parsing, local hosts, tracking parameters
\**************************************************************/

#ifndef URL_H
    #define URL_H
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

namespace xnote::net { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// An http or https address, without its user part
struct Url {
    std::string scheme;
    std::string host; // lower case, without the brackets of IPv6
    std::uint16_t port = 0; // 0: the one of the scheme
    std::string path = "/";
    std::string query; // without "?"
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard std::optional<xnote::net::Url> parseUrl(const std::string_view text); // empty: not http(s), a user part, a control character
_cold _nodiscard std::string textOf(const xnote::net::Url& url);
_cold _nodiscard bool isLocalHost(const std::string_view host); // this computer or a private network
_cold _nodiscard std::string encode(const std::string_view value); // percent encoding of one query value

} // namespace end
#endif /* URL_H */
