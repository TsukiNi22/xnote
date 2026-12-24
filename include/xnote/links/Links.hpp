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
##  @file Links.hpp

File Description:
##  The state of a link, its preview, its Internet Archive copy, its cleaned page
\**************************************************************/

#ifndef LINKS_H
    #define LINKS_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/net/http/IClient.hpp" // xnote::net::http::IClient, Reply
    #include "xnote/links/Reader.hpp"     // xnote::links::Page
    #include <string_view>                // std::string_view
    #include <string>                     // std::string

namespace xnote::links { // namespace start
//----------------------------------------------------------------//
/* ENUM, STRUCT */

enum class Status {
    Ok,
    Redirect,
    Slow,
    Gone, // 404, 410
    Dead, // no answer, a server error
    Archived // dead or gone, with a copy at the Internet Archive
};

struct Check {
    xnote::links::Status status = xnote::links::Status::Dead;
    long code = 0;
    std::string url; // after the redirects
    std::string archive; // the copy offered for a dead link
    long elapsed = 0; // milliseconds
};

struct Snapshot {
    xnote::links::Page page;
    std::string url;
    std::string sha256; // of the page as received: the evidence of an archived page
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard std::string_view nameOf(const xnote::links::Status status);
_cold _nodiscard xnote::links::Status statusOf(const long code, const int redirects, const long elapsed);
_cold _nodiscard std::string archivedCopy(const std::string_view json); // of https://archive.org/wayback/available, empty for none
_cold _nodiscard xnote::links::Check check(const xnote::net::http::IClient& client, const std::string_view url, const std::string& proxy); // NetInvalidUrl, NetBlockedAddress
_cold _nodiscard xnote::links::Snapshot read(const xnote::net::http::IClient& client, const std::string_view url, const std::string& proxy); // NetInvalidUrl, NetBlockedAddress, NetRequestFailed

} // namespace end
#endif /* LINKS_H */
