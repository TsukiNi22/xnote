/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file Access.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#define _Security
#include <utils/utils.hpp>
#include "xnote/server/Access.hpp"
#include <string_view>
#include <algorithm>
#include <optional>
#include <utility>
#include <cstdint>
#include <cstddef>
#include <cctype>
#include <string>
#include <mutex>

#define XNOTE_SESSIONS_MAX 16 // live cookies: one per window, the oldest goes first
#define XNOTE_COOKIE_NAME "xn_session"

/* ------------------------------- helpers ------------------------------- */

namespace {

std::string lower(const std::string_view text)
{
    std::string out(text);

    std::transform(out.begin(), out.end(), out.begin(), [](const unsigned char c) {return static_cast<char>(std::tolower(c));});
    return out;
}

} // namespace

/* ------------------------------- Access ------------------------------- */

std::string xnote::server::Access::token_(void)
{
    static const char* hex = "0123456789abcdef";
    utils::security::encryption::AESKey generator;
    const std::string bytes = generator.generateRandomBytes(32);
    std::string out;

    for (const char c: bytes) {
        out += hex[(static_cast<unsigned char>(c) >> 4) & 0xF];
        out += hex[static_cast<unsigned char>(c) & 0xF];
    }
    return out;
}

void xnote::server::Access::bind(const std::uint16_t port)
{
    std::lock_guard lock(this->_lock);
    const std::string suffix = ":" + std::to_string(port);

    this->_hosts = {"127.0.0.1" + suffix, "localhost" + suffix};
    this->_origins = {"http://127.0.0.1" + suffix, "http://localhost" + suffix};
}

std::string xnote::server::Access::issueTicket(void)
{
    std::lock_guard lock(this->_lock);

    this->_ticket = xnote::server::Access::token_();
    this->_ticketExpiry = this->_now() + this->_ttl;
    return this->_ticket;
}

std::optional<std::string> xnote::server::Access::redeem(const std::string_view ticket)
{
    std::lock_guard lock(this->_lock);
    const std::string issued = std::move(this->_ticket); // single use: gone whatever the answer
    std::string session;

    this->_ticket.clear();
    if (this->_revoked || issued.empty() || this->_now() > this->_ticketExpiry) return std::nullopt;
    if (!xnote::server::Access::equals(issued, ticket)) return std::nullopt;
    session = xnote::server::Access::token_();
    this->_sessions.push_back(session);
    if (this->_sessions.size() > XNOTE_SESSIONS_MAX) this->_sessions.erase(this->_sessions.begin());
    return session;
}

bool xnote::server::Access::hasSession(const std::string_view cookieHeader) const
{
    const std::string value = xnote::server::Access::cookieValue(cookieHeader, XNOTE_COOKIE_NAME);
    std::lock_guard lock(this->_lock);
    bool found = false;

    if (value.empty()) return false;
    for (const std::string& session: this->_sessions) // no early exit: the time does not tell which one matched
        found = xnote::server::Access::equals(session, value) || found;
    return found;
}

std::string xnote::server::Access::cookie(const std::string_view session) const // xstyle: ignore CPP-SINGLE-STATEMENT (uses a file-local define)
{
    return std::string(XNOTE_COOKIE_NAME) + "=" + std::string(session) + "; Path=/; HttpOnly; SameSite=Strict";
}

void xnote::server::Access::revoke(void) noexcept
{
    std::lock_guard lock(this->_lock);

    this->_revoked = true;
    this->_sessions.clear();
    this->_ticket.clear();
}

bool xnote::server::Access::revoked(void) const
{
    std::lock_guard lock(this->_lock);

    return this->_revoked;
}

bool xnote::server::Access::hostAllowed(const std::string_view host) const
{
    const std::string value = lower(host);
    std::lock_guard lock(this->_lock);

    return std::find(this->_hosts.begin(), this->_hosts.end(), value) != this->_hosts.end();
}

bool xnote::server::Access::originAllowed(const std::string_view origin) const
{
    const std::string value = lower(origin);
    std::lock_guard lock(this->_lock);

    return std::find(this->_origins.begin(), this->_origins.end(), value) != this->_origins.end(); // "null" is not in the list
}

bool xnote::server::Access::equals(const std::string_view a, const std::string_view b)
{
    unsigned char diff = a.size() == b.size() ? 0 : 1;
    const std::size_t size = std::min(a.size(), b.size());

    for (std::size_t i = 0; i < size; ++i)
        diff |= static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i]);
    return diff == 0;
}

std::string xnote::server::Access::cookieValue(const std::string_view header, const std::string_view name)
{
    std::size_t from = 0;

    while (from < header.size()) {
        std::size_t to = header.find(';', from);
        std::string_view item;

        if (to == std::string_view::npos) to = header.size();
        item = header.substr(from, to - from);
        while (!item.empty() && item.front() == ' ') item.remove_prefix(1);
        if (item.size() > name.size() && item.substr(0, name.size()) == name && item[name.size()] == '=')
            return std::string(item.substr(name.size() + 1));
        from = to + 1;
    }
    return {};
}
