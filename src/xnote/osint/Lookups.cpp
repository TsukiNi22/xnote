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
##  @file Lookups.cpp

File Description:
##  The requests of the built-in lookups
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>         // utils::exception
#include "xnote/net/Fingerprint.hpp" // xnote::net::sha256Hex
#include "xnote/osint/Lookups.hpp"
#include "xnote/net/Url.hpp"       // xnote::net::encode
#include <x/net/socket/IpAddress.hpp> // x::net::IpAddress
#include <algorithm>               // std::find_if
#include <cctype>                  // std::tolower
#include <array>                   // std::array

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
namespace osint = xnote::osint;
namespace http = xnote::net::http;

namespace {
struct Source {
    std::string_view name;
    std::array<osint::Seed, 2> seeds; // the second one repeats the first when there is one only
};

constexpr std::array<Source, 14> SOURCES = {{
    {"mx", {osint::Seed::Email, osint::Seed::Email}}, {"gravatar", {osint::Seed::Email, osint::Seed::Email}},
    {"hibp", {osint::Seed::Email, osint::Seed::Email}}, {"libphonenumber", {osint::Seed::Phone, osint::Seed::Phone}},
    {"rdap", {osint::Seed::Domain, osint::Seed::Ip}}, {"dns", {osint::Seed::Domain, osint::Seed::Ip}},
    {"crtsh", {osint::Seed::Domain, osint::Seed::Domain}}, {"internetdb", {osint::Seed::Ip, osint::Seed::Ip}},
    {"wayback", {osint::Seed::Domain, osint::Seed::Domain}}, {"nominatim", {osint::Seed::Place, osint::Seed::Place}},
    {"wikidata", {osint::Seed::Name, osint::Seed::Name}}, {"wikipedia", {osint::Seed::Name, osint::Seed::Name}},
    {"gleif", {osint::Seed::Name, osint::Seed::Name}}, {"fr-entreprises", {osint::Seed::Name, osint::Seed::Name}}
}};

std::string lowered(std::string text)
{
    for (char& c: text)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

// The name of the PTR record of an address
std::string reverse_of(const std::string_view ip)
{
    constexpr std::string_view HEX = "0123456789abcdef";
    const std::optional<x::net::IpAddress> address = x::net::IpAddress::parse(ip);
    std::string out;

    if (!address) return "";
    const std::array<std::uint8_t, 16>& bytes = address->bytes();

    for (std::size_t i = address->isV4() ? 4 : bytes.size(); i > 0; --i) {
        if (address->isV4()) out += std::to_string(bytes[i - 1]) + ".";
        else out += std::string{HEX[bytes[i - 1] & 0xF], '.', HEX[bytes[i - 1] >> 4], '.'};
    }
    return out + (address->isV4() ? "in-addr.arpa" : "ip6.arpa");
}

std::vector<std::string> addresses(const osint::LookupRequest& request, const osint::Seed type)
{
    const std::string& tool = request.tool;
    const std::string value = xnote::net::encode(request.seed);
    const std::string doh = "https://cloudflare-dns.com/dns-query?name=";

    if (tool == "mx") return {doh + xnote::net::encode(request.seed.substr(request.seed.find('@') + 1)) + "&type=MX"};
    if (tool == "dns" && type == osint::Seed::Ip) return {doh + xnote::net::encode(reverse_of(request.seed)) + "&type=PTR"};
    if (tool == "dns") return {doh + value + "&type=A", doh + value + "&type=AAAA", doh + value + "&type=MX", doh + value + "&type=NS", doh + value + "&type=TXT"};
    if (tool == "gravatar") return {"https://api.gravatar.com/v3/profiles/" + xnote::net::sha256Hex(lowered(request.seed))};
    if (tool == "hibp") return {"https://haveibeenpwned.com/api/v3/breachedaccount/" + value + "?truncateResponse=false"};
    if (tool == "rdap") return {std::string("https://rdap.org/") + (type == osint::Seed::Ip ? "ip/" : "domain/") + value};
    if (tool == "crtsh") return {"https://crt.sh/?q=%25." + value + "&output=json"};
    if (tool == "internetdb") return {"https://internetdb.shodan.io/" + value};
    if (tool == "wayback") return {"https://web.archive.org/cdx/search/cdx?url=" + value + "&output=json&fl=timestamp,original&collapse=timestamp:4&limit=100"};
    if (tool == "nominatim") return {"https://nominatim.openstreetmap.org/search?format=jsonv2&limit=10&q=" + value};
    if (tool == "wikidata") return {"https://www.wikidata.org/w/api.php?action=wbsearchentities&format=json&language=en&search=" + value};
    if (tool == "wikipedia") return {"https://en.wikipedia.org/w/rest.php/v1/search/page?limit=10&q=" + value};
    if (tool == "gleif") return {"https://api.gleif.org/api/v1/lei-records?page%5Bsize%5D=10&filter%5Bentity.legalName%5D=" + value};
    return {"https://recherche-entreprises.api.gouv.fr/search?per_page=10&q=" + value};
}
} // namespace

std::vector<std::string_view> osint::lookupNames(void)
{
    std::vector<std::string_view> names;

    for (const Source& source: SOURCES)
        names.push_back(source.name);
    return names;
}

bool osint::isLookup(const std::string_view tool)
{
    return std::any_of(SOURCES.begin(), SOURCES.end(), [tool](const Source& source) -> bool { return source.name == tool; });
}

osint::Answer osint::lookup(const http::IClient& client, const osint::LookupRequest& request)
{
    const std::optional<osint::Seed> type = osint::seedOf(request.seedType);
    const Source* source = std::find_if(SOURCES.begin(), SOURCES.end(), [&request](const Source& one) -> bool { return one.name == request.tool; });

    if (source == SOURCES.end()) throw ErrorException(ExternalCode::OsintToolMissing, request.tool);
    if (!type || (source->seeds[0] != *type && source->seeds[1] != *type) || !osint::isValidSeed(*type, request.seed))
        throw ErrorException(ExternalCode::OsintInvalidSeed);
    osint::Answer answer{request.tool, request.seedType, request.seed, {}, "", ""};

    if (request.tool == "libphonenumber") {
        answer.rows = osint::phoneRows(request.seed);
        answer.raw = request.seed;
        answer.fingerprint = xnote::net::sha256Hex(answer.raw);
        return answer;
    }
    if (request.tool == "hibp" && request.key.empty()) throw ErrorException(ExternalCode::OsintToolMissing, "Have I Been Pwned needs your own API key");
    for (const std::string& url: addresses(request, *type)) {
        http::Call call;

        call.url = url;
        if (request.tool == "dns" || request.tool == "mx") call.headers = {"Accept: application/dns-json"};
        if (request.tool == "hibp") call.headers = {"hibp-api-key: " + request.key};
        if (request.tool == "nominatim") call.spacing = std::chrono::milliseconds(1000); // usage policy of the service
        const http::Reply reply = client.send(call, request.proxy);

        // 404: nothing known about this seed
        if (reply.status == 404) continue;
        if (reply.status != 200) throw ErrorException(ExternalCode::NetRequestFailed, request.tool + " answered " + std::to_string(reply.status));
        if (reply.truncated) throw ErrorException(ExternalCode::NetRequestFailed, request.tool + " answered too much");
        for (osint::Row& row: osint::rowsOf(request.tool, reply.body))
            answer.rows.push_back(std::move(row));
        answer.raw += (answer.raw.empty() ? "" : "\n") + reply.body;
    }
    answer.fingerprint = xnote::net::sha256Hex(answer.raw);
    return answer;
}
