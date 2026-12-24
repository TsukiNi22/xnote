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
##  @file Lookups.hpp

File Description:
##  The built-in lookups: free services without key (HIBP: the key of the user), and the offline phone prefixes
\**************************************************************/

#ifndef LOOKUPS_H
    #define LOOKUPS_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/net/http/IClient.hpp" // xnote::net::http::IClient
    #include "xnote/osint/Answer.hpp"     // xnote::osint::Answer, Seed
    #include <string_view>                // std::string_view
    #include <functional>                 // std::function
    #include <string>                     // std::string
    #include <vector>                     // std::vector

namespace xnote::osint { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct LookupRequest {
    std::string tool;
    std::string seedType;
    std::string seed;
    std::string proxy; // of the route
    std::string key; // of the service, empty for none; sent in a header only
    std::function<bool()> stopped = {}; // of a tool: true ends it, empty: never
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard std::vector<std::string_view> lookupNames(void);
_cold _nodiscard bool isLookup(const std::string_view tool);
_cold _nodiscard std::vector<xnote::osint::Row> rowsOf(const std::string_view tool, const std::string_view body); // of a JSON answer, empty when it holds nothing
_cold _nodiscard std::vector<xnote::osint::Row> phoneRows(const std::string_view number); // offline: country of the calling code
_cold _nodiscard xnote::osint::Answer lookup(const xnote::net::http::IClient& client, const xnote::osint::LookupRequest& request); // OsintInvalidSeed, OsintToolMissing, NetRequestFailed

} // namespace end
#endif /* LOOKUPS_H */
