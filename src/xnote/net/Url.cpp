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
##  @file Url.cpp

File Description:
##  URLs of the outside world
\**************************************************************/

#include "xnote/net/Url.hpp"
#include <x/net/socket/IpAddress.hpp> // x::net::IpAddress
#include <algorithm>                  // std::transform
#include <charconv>                   // std::from_chars
#include <cctype>                     // std::tolower, std::isalnum

std::optional<xnote::net::Url> xnote::net::parseUrl(const std::string_view text)
{
    if (text.size() > 8192) return std::nullopt;
    for (const char c: text)
        if (static_cast<unsigned char>(c) <= 32 || c == 127 || c == '\\') return std::nullopt;
    xnote::net::Url url;
    const std::size_t scheme = text.find("://");

    if (scheme == std::string_view::npos) return std::nullopt;
    url.scheme = std::string(text.substr(0, scheme));
    std::transform(url.scheme.begin(), url.scheme.end(), url.scheme.begin(), [](const unsigned char c) -> char { return static_cast<char>(std::tolower(c)); });
    if (url.scheme != "http" && url.scheme != "https") return std::nullopt;
    std::string_view rest = text.substr(scheme + 3);

    rest = rest.substr(0, rest.find('#'));
    const std::size_t end = rest.find_first_of("/?");
    std::string_view authority = rest.substr(0, end);

    // '%': libcurl would decode it, the host read here would not be the host reached
    if (authority.empty() || authority.find_first_of("@%") != std::string_view::npos) return std::nullopt;
    std::string_view port;

    if (authority.front() == '[') {
        const std::size_t close = authority.find(']');

        if (close == std::string_view::npos) return std::nullopt;
        url.host = std::string(authority.substr(1, close - 1));
        if (close + 1 < authority.size()) {
            if (authority[close + 1] != ':') return std::nullopt;
            port = authority.substr(close + 2);
        }
    } else {
        const std::size_t colon = authority.find(':');

        url.host = std::string(authority.substr(0, colon));
        if (colon != std::string_view::npos) port = authority.substr(colon + 1);
    }
    if (url.host.empty()) return std::nullopt;
    std::transform(url.host.begin(), url.host.end(), url.host.begin(), [](const unsigned char c) -> char { return static_cast<char>(std::tolower(c)); });
    if (!port.empty() && std::from_chars(port.data(), port.data() + port.size(), url.port).ptr != port.data() + port.size()) return std::nullopt;
    if (end == std::string_view::npos) return url;
    rest = rest.substr(end);
    const std::size_t question = rest.find('?');

    if (question != 0) url.path = std::string(rest.substr(0, question));
    if (question != std::string_view::npos) url.query = std::string(rest.substr(question + 1));
    return url;
}

std::string xnote::net::textOf(const xnote::net::Url& url)
{
    const bool six = url.host.find(':') != std::string::npos;
    std::string out = url.scheme + "://" + (six ? "[" + url.host + "]" : url.host);

    if (url.port != 0) out += ":" + std::to_string(url.port);
    out += url.path;
    if (!url.query.empty()) out += "?" + url.query;
    return out;
}

bool xnote::net::isLocalHost(std::string_view host)
{
    if (host.ends_with('.')) host.remove_suffix(1); // "localhost." is the same name
    if (host.empty() || host == "localhost" || host.ends_with(".localhost") || host.ends_with(".local") || host.ends_with(".internal")) return true;
    const std::optional<x::net::IpAddress> address = x::net::IpAddress::parse(host);

    if (!address) {
        // A host which ends in a number is read as an IPv4 by libcurl (127.1, 0x7f000001, 0177.0.0.1): refused as local
        const std::string_view last = host.substr(host.rfind('.') + 1);
        const bool hex = last.starts_with("0x") || last.starts_with("0X");
        const bool number = hex ? last.find_first_not_of("0123456789abcdefABCDEF", 2) == std::string_view::npos
            : last.find_first_not_of("0123456789") == std::string_view::npos;

        return number || host.find(':') != std::string_view::npos;
    }
    return address->isAny() || address->isLoopback() || address->isLocal() || address->isTailnet();
}

std::string xnote::net::encode(const std::string_view value)
{
    static constexpr std::string_view HEX = "0123456789ABCDEF";
    std::string out;

    for (const char c: value) {
        const unsigned char byte = static_cast<unsigned char>(c);

        if (byte < 128 && (std::isalnum(byte) != 0 || std::string_view("-._~").find(c) != std::string_view::npos)) out.push_back(c);
        else out += {'%', HEX[byte >> 4], HEX[byte & 15]};
    }
    return out;
}
