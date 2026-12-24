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
##  @file Search.hpp

File Description:
##  The web search tabs: each query goes to one service, its answer becomes results
\**************************************************************/

#ifndef SEARCH_H
    #define SEARCH_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/net/http/IClient.hpp" // xnote::net::http::IClient
    #include <string_view>                // std::string_view
    #include <string>                     // std::string
    #include <vector>                     // std::vector

namespace xnote::net::search { // namespace start
//----------------------------------------------------------------//
/* ENUM, STRUCT */

enum class Tab {
    Web, // the SearXNG instance of the user
    Words, // Wiktionary
    Knowledge, // Wikipedia
    Images, // Openverse, open licenses only
    Places, // Nominatim
    Archive // Wayback Machine
};

struct Result {
    std::string title;
    std::string url;
    std::string snippet = "";
    std::string date = "";
    std::string source = "";
    std::string author = ""; // images
    std::string license = ""; // images
    std::string kind = ""; // places: the type, words: the part of speech
    std::string latitude = "";
    std::string longitude = "";
    std::string status = ""; // archive
    std::string size = "";
    std::vector<std::string> paragraphs = {}; // definitions, summary
};

struct Request {
    xnote::net::search::Tab tab;
    std::string query;
    std::string proxy; // of the route
    std::string searxng = ""; // address of the instance, for the web tab
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard bool tabOf(const std::string_view name, xnote::net::search::Tab& tab); // web, words, knowledge, images, places, archive
_cold _nodiscard std::string plainText(const std::string_view html); // without tags, the common entities decoded
_cold _nodiscard std::vector<xnote::net::search::Result> resultsOf(const xnote::net::search::Tab tab, const std::string_view body, const std::string_view query);
_cold _nodiscard std::vector<xnote::net::search::Result> search(const xnote::net::http::IClient& client, const xnote::net::search::Request& request); // NetInvalidUrl, NetBlockedAddress, NetRequestFailed

} // namespace end
#endif /* SEARCH_H */
