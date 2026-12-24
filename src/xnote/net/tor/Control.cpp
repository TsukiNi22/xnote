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
##  @file Control.cpp

File Description:
##  The control port of Tor
\**************************************************************/

#include "xnote/net/tor/Control.hpp"
#include <charconv> // std::from_chars

namespace {
// The number at the start of a text
std::optional<std::uint32_t> number(const std::string_view text)
{
    std::uint32_t value = 0;

    if (std::from_chars(text.data(), text.data() + text.size(), value).ec != std::errc{}) return std::nullopt;
    return value;
}

} // namespace

// The port which follows the first "127.0.0.1:" after a marker
std::optional<std::uint16_t> xnote::net::tor::portOf(const std::string_view text, const std::string_view marker)
{
    static constexpr std::string_view HOST = "127.0.0.1:";
    const std::size_t at = text.find(marker);

    if (at == std::string_view::npos) return std::nullopt;
    const std::size_t host = text.find(HOST, at);

    if (host == std::string_view::npos) return std::nullopt;
    const std::optional<std::uint32_t> port = number(text.substr(host + HOST.size()));

    if (!port || *port == 0 || *port > 65535) return std::nullopt;
    return static_cast<std::uint16_t>(*port);
}

int xnote::net::tor::progress(const std::string_view reply)
{
    static constexpr std::string_view KEY = "PROGRESS=";
    const std::size_t at = reply.find(KEY);

    if (at == std::string_view::npos) return 0;
    return static_cast<int>(number(reply.substr(at + KEY.size())).value_or(0));
}

std::optional<bool> xnote::net::tor::ended(const std::string_view reply)
{
    if (!reply.ends_with("\r\n")) return std::nullopt;
    const std::size_t before = reply.rfind('\n', reply.size() - 2);
    const std::string_view last = reply.substr(before == std::string_view::npos ? 0 : before + 1);

    if (last.size() < 4 || last[3] != ' ') return std::nullopt;
    return last.starts_with("250");
}
