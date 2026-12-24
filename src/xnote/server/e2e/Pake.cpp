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
##  @file Pake.cpp

File Description:
##  CPace: generator string, Elligator 2 map, shares, session key and confirmation tags
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/server/e2e/Pake.hpp"
#include <openssl/crypto.h>
#include <openssl/hmac.h>
#include <openssl/evp.h>
#include <monocypher.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <span>

/* ------------------------------- helpers ------------------------------- */

namespace {

constexpr std::string_view DSI = "CPace255";
constexpr std::string_view ISK_LABEL = "CPace255_ISK";
constexpr std::string_view MAC_LABEL = "CPaceMac";
constexpr std::size_t SHA512_BLOCK = 128;

void prepend_length(std::string& out, const std::string_view part)
{
    std::size_t length = part.size();

    do { // unsigned LEB128
        const std::uint8_t low = static_cast<std::uint8_t>(length & 0x7F);

        length >>= 7;
        out += static_cast<char>(length > 0 ? low | 0x80 : low);
    } while (length > 0);
    out += part;
}

// p = 2^255 - 19, little endian
xnote::server::e2e::Point prime(void)
{
    xnote::server::e2e::Point p;

    p.fill(0xFF);
    p[0] = 0xED;
    p[31] = 0x7F;
    return p;
}

// a - b on 256 bits, little endian; true when it borrowed (a < b)
bool subtract(const xnote::server::e2e::Point& a, const xnote::server::e2e::Point& b, xnote::server::e2e::Point& out)
{
    std::uint32_t borrow = 0;

    for (std::size_t i = 0; i < a.size(); ++i) {
        const std::uint32_t value = static_cast<std::uint32_t>(a[i]) - b[i] - borrow;

        out[i] = static_cast<std::uint8_t>(value);
        borrow = (value >> 8) & 1;
    }
    return borrow != 0;
}

// RFC 7748 decoding (bit 255 dropped) then Elligator 2. Monocypher reads 254 bits and the map only depends on r^2:
// r is reduced mod p, and replaced by p - r (same square) when bit 254 is set. Not secret dependent beyond the hash of the code
xnote::server::e2e::Point map_to_curve(xnote::server::e2e::Point r)
{
    const xnote::server::e2e::Point p = prime();
    xnote::server::e2e::Point other;
    xnote::server::e2e::Point out;

    r[31] &= 0x7F;
    if (!subtract(r, p, other)) r = other;
    if (r[31] & 0x40) {
        (void)subtract(p, r, other);
        r = other;
    }
    crypto_elligator_map(out.data(), r.data());
    crypto_wipe(r.data(), r.size());
    crypto_wipe(other.data(), other.size());
    return out;
}

} // namespace

/* ------------------------------- CPace --------------------------------- */

std::string xnote::server::e2e::lv_cat(const std::initializer_list<std::string_view> parts)
{
    std::string out;

    for (const std::string_view part: parts)
        prepend_length(out, part);
    return out;
}

std::string xnote::server::e2e::sha512(const std::string_view bytes)
{
    std::string out(xnote::server::e2e::HASH_SIZE, '\0');
    unsigned int size = 0;

    if (EVP_Digest(bytes.data(), bytes.size(), reinterpret_cast<unsigned char*>(out.data()), &size, EVP_sha512(), nullptr) != 1) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoBackend, "SHA-512");
    return out;
}

std::string xnote::server::e2e::hmac_sha512(const std::span<const std::uint8_t> key, const std::string_view bytes)
{
    std::string out(xnote::server::e2e::HASH_SIZE, '\0');
    unsigned int size = 0;

    if (!HMAC(EVP_sha512(), key.data(), static_cast<int>(key.size()), reinterpret_cast<const unsigned char*>(bytes.data()), bytes.size(), reinterpret_cast<unsigned char*>(out.data()), &size)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoBackend, "HMAC-SHA-512");
    return out;
}

xnote::server::e2e::Point xnote::server::e2e::pake_generator(const std::span<const std::uint8_t> password, const std::string_view ci, const std::string_view sid)
{
    std::string head;
    std::string dsi;
    std::string text;
    std::string tail;
    xnote::server::e2e::Point point;

    prepend_length(head, xnote::server::e2e::as_text(password));
    prepend_length(dsi, DSI);
    const std::size_t padding = SHA512_BLOCK - std::min(SHA512_BLOCK, 1 + head.size() + dsi.size()); // the password alone fills the first block

    tail = xnote::server::e2e::lv_cat({std::string(padding, '\0'), ci, sid});
    text.reserve(dsi.size() + head.size() + tail.size()); // one copy of the password, wiped below
    text += dsi;
    text += head;
    text += tail;

    std::string hash = xnote::server::e2e::sha512(text);

    std::copy_n(hash.begin(), point.size(), point.begin());
    OPENSSL_cleanse(head.data(), head.size());
    OPENSSL_cleanse(text.data(), text.size());
    const xnote::server::e2e::Point generator = map_to_curve(point);

    OPENSSL_cleanse(hash.data(), hash.size());
    crypto_wipe(point.data(), point.size());
    return generator;
}

xnote::server::e2e::Point xnote::server::e2e::pake_share(const std::span<const std::uint8_t> scalar, const xnote::server::e2e::Point& generator)
{
    xnote::server::e2e::Point share;

    if (scalar.size() != xnote::server::e2e::POINT_SIZE) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidSize, "scalar");
    crypto_x25519(share.data(), scalar.data(), generator.data());
    return share;
}

std::optional<xnote::crypto::SecureBuffer> xnote::server::e2e::pake_secret(const std::span<const std::uint8_t> scalar, const xnote::server::e2e::Point& peer)
{
    xnote::crypto::SecureBuffer secret(xnote::server::e2e::POINT_SIZE);
    std::uint8_t any = 0;

    if (scalar.size() != xnote::server::e2e::POINT_SIZE) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidSize, "scalar");
    crypto_x25519(secret.span().data(), scalar.data(), peer.data());
    for (const std::uint8_t byte: secret.span())
        any |= byte;
    if (any == 0) return std::nullopt;
    return secret;
}

xnote::crypto::SecureBuffer xnote::server::e2e::pake_key(const std::string_view sid, const std::span<const std::uint8_t> secret, const xnote::server::e2e::Point& ya, const std::string_view ada, const xnote::server::e2e::Point& yb, const std::string_view adb)
{
    std::string text = xnote::server::e2e::lv_cat({ISK_LABEL, sid, xnote::server::e2e::as_text(secret)});

    text += xnote::server::e2e::lv_cat({xnote::server::e2e::as_text(ya), ada});
    text += xnote::server::e2e::lv_cat({xnote::server::e2e::as_text(yb), adb});

    std::string hash = xnote::server::e2e::sha512(text);
    xnote::crypto::SecureBuffer isk = xnote::crypto::SecureBuffer::from(xnote::server::e2e::as_bytes(hash));

    OPENSSL_cleanse(text.data(), text.size());
    OPENSSL_cleanse(hash.data(), hash.size());
    return isk;
}

std::string xnote::server::e2e::pake_tag(const std::span<const std::uint8_t> isk, const std::string_view sid, const xnote::server::e2e::Point& share, const std::string_view ad)
{
    std::string text(MAC_LABEL);

    text += sid;
    text += xnote::server::e2e::as_text(isk);

    std::string key = xnote::server::e2e::sha512(text);
    std::string tag = xnote::server::e2e::hmac_sha512(xnote::server::e2e::as_bytes(key), xnote::server::e2e::lv_cat({xnote::server::e2e::as_text(share), ad}));

    OPENSSL_cleanse(text.data(), text.size());
    OPENSSL_cleanse(key.data(), key.size());
    return tag;
}
