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
##  @file Pairing.cpp

File Description:
##  Code, attempts, pending pairings and devices: CPace responder side
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/server/e2e/Pairing.hpp"
#include "xnote/crypto/Random.hpp"
#include "xnote/server/Access.hpp"
#include <openssl/crypto.h>
#include <string_view>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <chrono>
#include <string>
#include <vector>
#include <mutex>
#include <span>

/* ------------------------------- helpers ------------------------------- */

namespace {

constexpr std::string_view ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"; // Crockford: no I L O U
constexpr std::string_view HEX = "0123456789abcdef";
constexpr std::size_t NAME_MAX_BYTES = 64;
constexpr std::size_t PENDING_MAX = 8;
constexpr std::chrono::seconds PENDING_LIFE(60);

// printable text, cut before a UTF-8 character
std::string clean_name(const std::string_view name)
{
    std::string out;

    for (const char c: name)
        if (static_cast<unsigned char>(c) >= 0x20 && c != 0x7F) out += c;
    if (out.size() > NAME_MAX_BYTES) {
        std::size_t size = NAME_MAX_BYTES;

        while (size > 0 && (static_cast<unsigned char>(out[size]) & 0xC0) == 0x80)
            --size;
        out.resize(size);
    }
    return out.empty() ? std::string("device") : out;
}

std::string new_id(void)
{
    std::string id;

    for (const std::uint8_t byte: xnote::crypto::random::bytes(8)) {
        id += HEX[byte >> 4];
        id += HEX[byte & 0xF];
    }
    return id;
}

std::int64_t now_seconds(void)
{
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

[[noreturn]] void refused(const char* what)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerPairingFailed, what);
}

} // namespace

/* ------------------------------- Pairing ------------------------------- */

xnote::server::e2e::Pairing::Pairing()
{
    this->renew_();
}

void xnote::server::e2e::Pairing::renew_(void)
{
    xnote::crypto::SecureBuffer code(xnote::server::e2e::CODE_SIZE);

    for (std::uint8_t& c: code.span())
        c = static_cast<std::uint8_t>(ALPHABET[xnote::crypto::random::uniform(ALPHABET.size())]);
    this->_code = std::move(code);
    this->_attempts = 0;
    if (this->_announce) {
        std::string shown(xnote::server::e2e::as_text(this->_code.span()));

        shown.insert(xnote::server::e2e::CODE_SIZE / 2, "-");
        this->_announce(shown);
        OPENSSL_cleanse(shown.data(), shown.size());
    }
}

void xnote::server::e2e::Pairing::renew(void)
{
    const std::lock_guard<std::mutex> lock(this->_lock);

    this->renew_();
}

std::string xnote::server::e2e::Pairing::getCode(void) const
{
    const std::lock_guard<std::mutex> lock(this->_lock);
    std::string shown(xnote::server::e2e::as_text(this->_code.span()));

    shown.insert(xnote::server::e2e::CODE_SIZE / 2, "-");
    return shown;
}

xnote::server::e2e::Offer xnote::server::e2e::Pairing::start(const std::string_view sid, const xnote::server::e2e::Point& share, const std::string_view name)
{
    const std::lock_guard<std::mutex> lock(this->_lock);
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

    if (sid.size() != xnote::server::e2e::SESSION_SIZE) refused("session id");
    if (this->_links.size() >= xnote::server::e2e::DEVICE_MAX) throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerDeviceLimit);

    const xnote::server::e2e::Point generator = xnote::server::e2e::pake_generator(this->_code.span(), xnote::server::e2e::PAIR_CI, sid);
    const xnote::crypto::SecureBuffer scalar = xnote::crypto::random::secret(xnote::server::e2e::POINT_SIZE);
    xnote::server::e2e::Offer offer;

    ++this->_attempts;
    offer.share = xnote::server::e2e::pake_share(scalar.span(), generator);

    const std::optional<xnote::crypto::SecureBuffer> secret = xnote::server::e2e::pake_secret(scalar.span(), share);

    if (!secret) refused("share");

    const xnote::crypto::SecureBuffer isk = xnote::server::e2e::pake_key(sid, secret->span(), share, name, offer.share, xnote::server::e2e::PAIR_SERVER);
    const std::shared_ptr<xnote::server::e2e::Link> link = std::make_shared<xnote::server::e2e::Link>();

    offer.id = new_id();
    offer.tag = xnote::server::e2e::pake_tag(isk.span(), sid, offer.share, xnote::server::e2e::PAIR_SERVER);
    link->device.id = offer.id;
    link->device.name = clean_name(name);
    link->keys = xnote::server::e2e::link_keys(isk.span());
    std::erase_if(this->_pending, [now](const Pending& pending) {return pending.expiry < now;});
    if (this->_pending.size() >= PENDING_MAX) this->_pending.erase(this->_pending.begin());
    this->_pending.push_back({offer.id, xnote::server::e2e::pake_tag(isk.span(), sid, share, name), link, now + PENDING_LIFE});
    if (this->_attempts >= xnote::server::e2e::ATTEMPT_MAX) this->renew_(); // this answer keeps the values of the old code
    return offer;
}

void xnote::server::e2e::Pairing::finish(const std::string_view id, const std::string_view tag)
{
    const std::lock_guard<std::mutex> lock(this->_lock);
    const std::vector<Pending>::iterator found = std::find_if(this->_pending.begin(), this->_pending.end(), [id](const Pending& pending) {return pending.id == id;});

    if (found == this->_pending.end()) refused("no pairing under way");

    const Pending pending = *found;

    this->_pending.erase(found); // one try
    if (pending.expiry < std::chrono::steady_clock::now() || !xnote::server::Access::equals(pending.expected, tag)) refused("wrong code");
    if (this->_links.size() >= xnote::server::e2e::DEVICE_MAX) throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerDeviceLimit);
    pending.link->device.since = now_seconds();
    pending.link->device.seen = pending.link->device.since;
    pending.link->device.rights = std::exchange(this->_next, {});
    this->_links.push_back(pending.link);
    this->renew_();
}

std::shared_ptr<xnote::server::e2e::Link> xnote::server::e2e::Pairing::find(const std::string_view id) const
{
    const std::lock_guard<std::mutex> lock(this->_lock);

    for (const std::shared_ptr<xnote::server::e2e::Link>& link: this->_links)
        if (link->device.id == id) return link;
    return nullptr;
}

bool xnote::server::e2e::Pairing::setRights(const std::string_view id, const xnote::server::Rights& rights)
{
    const std::lock_guard<std::mutex> lock(this->_lock);

    for (const std::shared_ptr<xnote::server::e2e::Link>& link: this->_links) {
        if (link->device.id != id) continue;

        const std::lock_guard<std::mutex> guard(link->lock);

        link->device.rights = rights;
        return true;
    }
    return false;
}

void xnote::server::e2e::Pairing::setNextRights(const xnote::server::Rights& rights)
{
    const std::lock_guard<std::mutex> lock(this->_lock);

    this->_next = rights;
}

xnote::server::Rights xnote::server::e2e::Pairing::getNextRights(void) const
{
    const std::lock_guard<std::mutex> lock(this->_lock);

    return this->_next;
}

bool xnote::server::e2e::Pairing::allows(const std::shared_ptr<xnote::server::e2e::Link>& link, const xnote::server::Right right) const
{
    const std::lock_guard<std::mutex> lock(this->_lock);

    if (std::find(this->_links.begin(), this->_links.end(), link) == this->_links.end()) return false;

    const std::lock_guard<std::mutex> guard(link->lock);

    return right == xnote::server::Right::Tools ? link->device.rights.tools : link->device.rights.route;
}

std::vector<xnote::server::e2e::Device> xnote::server::e2e::Pairing::list(void) const
{
    const std::lock_guard<std::mutex> lock(this->_lock);
    std::vector<xnote::server::e2e::Device> out;

    for (const std::shared_ptr<xnote::server::e2e::Link>& link: this->_links) {
        const std::lock_guard<std::mutex> guard(link->lock);

        out.push_back(link->device);
    }
    return out;
}

bool xnote::server::e2e::Pairing::remove(const std::string_view id)
{
    const std::lock_guard<std::mutex> lock(this->_lock);

    return std::erase_if(this->_links, [id](const std::shared_ptr<xnote::server::e2e::Link>& link) {return link->device.id == id;}) > 0;
}

void xnote::server::e2e::Pairing::clear(void) noexcept
{
    const std::lock_guard<std::mutex> lock(this->_lock);

    this->_pending.clear();
    this->_links.clear();
}
