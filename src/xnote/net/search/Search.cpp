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
##  @file Search.cpp

File Description:
##  The request of each search tab
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>         // utils::exception
#include "xnote/net/search/Search.hpp"
#include "xnote/net/Json.hpp"      // xnote::net::Json
#include "xnote/net/Url.hpp"       // xnote::net::parseUrl, encode, isLocalHost
#include <array>                   // std::array

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
namespace search = xnote::net::search;
namespace http = xnote::net::http;

namespace {
http::Reply fetch(const http::IClient& client, const http::Call& call, const std::string& proxy)
{
    http::Reply reply = client.send(call, proxy);

    // Wiktionary answers 404 for a word it does not know
    if (reply.status != 200 && reply.status != 404) throw ErrorException(ExternalCode::NetRequestFailed, "status " + std::to_string(reply.status));
    if (reply.truncated) throw ErrorException(ExternalCode::NetRequestFailed, "answer too large");
    if (reply.status == 404) reply.body.clear();
    return reply;
}

std::string address_of(const search::Request& request)
{
    const std::string query = xnote::net::encode(request.query);

    switch (request.tab) {
        case search::Tab::Words: return "https://en.wiktionary.org/api/rest_v1/page/definition/" + query;
        case search::Tab::Knowledge: return "https://en.wikipedia.org/w/rest.php/v1/search/page?limit=8&q=" + query;
        case search::Tab::Images: return "https://api.openverse.org/v1/images/?page_size=20&license=cc0,pdm,by,by-sa&q=" + query;
        case search::Tab::Places: return "https://nominatim.openstreetmap.org/search?format=jsonv2&limit=10&q=" + query;
        case search::Tab::Archive: return "https://web.archive.org/cdx/search/cdx?url=" + query + "&output=json&fl=timestamp,original,statuscode,length&collapse=timestamp:6&limit=-40";
        default: return "";
    }
}
} // namespace

bool search::tabOf(const std::string_view name, search::Tab& tab)
{
    static constexpr std::array<std::string_view, 6> NAMES = {"web", "words", "knowledge", "images", "places", "archive"};

    for (std::size_t i = 0; i < NAMES.size(); ++i)
        if (NAMES[i] == name) {
            tab = static_cast<search::Tab>(i);
            return true;
        }
    return false;
}

std::vector<search::Result> search::search(const http::IClient& client, const search::Request& request)
{
    http::Call call;
    std::string proxy = request.proxy;

    call.url = address_of(request);
    if (request.tab == search::Tab::Places) call.spacing = std::chrono::milliseconds(1000); // usage policy of the service
    if (request.tab == search::Tab::Web) {
        const std::optional<xnote::net::Url> instance = xnote::net::parseUrl(request.searxng);

        if (!instance) throw ErrorException(ExternalCode::NetInvalidUrl, "no SearXNG instance: Settings, Sources & network");
        call.url = request.searxng + (request.searxng.ends_with('/') ? "" : "/") + "search?format=json&q=" + xnote::net::encode(request.query);
        call.allowLocal = true;
        // an instance of this computer or of the local network is out of reach of Tor: nothing leaves through xnote
        if (xnote::net::isLocalHost(instance->host)) proxy.clear();
    }
    std::vector<search::Result> results = search::resultsOf(request.tab, fetch(client, call, proxy).body, request.query);

    // the summary of the first page: a second request, to the same service
    if (request.tab == search::Tab::Knowledge && !results.empty()) {
        const std::string& url = results.front().url;
        http::Call summary;

        summary.url = "https://en.wikipedia.org/api/rest_v1/page/summary/" + url.substr(url.rfind('/') + 1);
        const http::Reply reply = fetch(client, summary, proxy);
        const xnote::net::Json json(reply.body);
        const std::string text = json.root() == nullptr ? "" : xnote::net::Json::text(json.root(), "extract");

        if (!text.empty()) results.front().paragraphs = {text};
    }
    return results;
}
