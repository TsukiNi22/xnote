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
##  @file Answer.cpp

File Description:
##  The seeds and their rules
\**************************************************************/

#include "xnote/osint/Answer.hpp"
#include "xnote/net/Url.hpp"       // xnote::net::isLocalHost
#include <x/net/socket/IpAddress.hpp> // x::net::IpAddress
#include <algorithm>               // std::all_of, std::count_if
#include <cctype>                  // std::isalnum, std::isdigit

namespace {
bool only(const std::string_view value, const std::string_view extra)
{
    return std::all_of(value.begin(), value.end(), [extra](const char c) -> bool {
        return std::isalnum(static_cast<unsigned char>(c)) != 0 || extra.find(c) != std::string_view::npos;
    });
}

bool is_domain(const std::string_view value)
{
    std::size_t start = 0;

    if (value.size() > 253 || value.find('.') == std::string_view::npos || !only(value, ".-")) return false;
    while (start <= value.size()) {
        std::size_t end = value.find('.', start);

        if (end == std::string_view::npos) end = value.size();
        const std::string_view label = value.substr(start, end - start);

        if (label.empty() || label.size() > 63 || label.front() == '-' || label.back() == '-') return false;
        start = end + 1;
    }
    // a numeric last label is an address, not a domain
    return std::isdigit(static_cast<unsigned char>(value.back())) == 0 && !xnote::net::isLocalHost(value);
}

bool is_email(const std::string_view value)
{
    const std::size_t at = value.find('@');

    return at != std::string_view::npos && at > 0 && at <= 64 && only(value.substr(0, at), "._%+-") && is_domain(value.substr(at + 1));
}

bool is_phone(const std::string_view value)
{
    const long digits = std::count_if(value.begin(), value.end(), [](const char c) -> bool { return std::isdigit(static_cast<unsigned char>(c)) != 0; });

    return value.size() <= 25 && digits >= 5 && std::all_of(value.begin(), value.end(), [](const char c) -> bool {
        return std::isdigit(static_cast<unsigned char>(c)) != 0 || std::string_view("+ .()-").find(c) != std::string_view::npos;
    });
}
} // namespace

std::optional<xnote::osint::Seed> xnote::osint::seedOf(const std::string_view name)
{
    static constexpr std::string_view NAMES[] = {"username", "email", "phone", "domain", "ip", "name", "place"};

    for (std::size_t i = 0; i < std::size(NAMES); ++i)
        if (NAMES[i] == name) return static_cast<xnote::osint::Seed>(i);
    return std::nullopt;
}

bool xnote::osint::isValidSeed(const xnote::osint::Seed type, const std::string_view value)
{
    // a leading '-' would be read as an option by a tool
    if (value.empty() || value.size() > 254 || value.front() == '-') return false;
    if (std::any_of(value.begin(), value.end(), [](const char c) -> bool { return static_cast<unsigned char>(c) < 0x20 || c == 0x7F; })) return false;
    if (type == xnote::osint::Seed::Username) return value.size() <= 64 && value.front() != '.' && only(value, "._-");
    if (type == xnote::osint::Seed::Email) return is_email(value);
    if (type == xnote::osint::Seed::Phone) return is_phone(value);
    if (type == xnote::osint::Seed::Domain) return is_domain(value);
    if (type == xnote::osint::Seed::Ip) return x::net::IpAddress::parse(value).has_value() && !xnote::net::isLocalHost(value);
    return value.size() <= 200;
}
