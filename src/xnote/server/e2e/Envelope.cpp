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
##  @file Envelope.cpp

File Description:
##  Frames of the tunnel: XChaCha20-Poly1305 of Monocypher, one key per direction
\**************************************************************/

#define _Attribute
#define _Exception
#define _SManip
#include <utils/utils.hpp>
#include "xnote/server/e2e/Envelope.hpp"
#include "xnote/server/e2e/Pake.hpp"
#include "xnote/crypto/Random.hpp"
#include <openssl/crypto.h>
#include <monocypher.h>
#include <string_view>
#include <optional>
#include <cstddef>
#include <cstdint>
#include <string>
#include <span>

/* ------------------------------- helpers ------------------------------- */

namespace {

xnote::crypto::SecureBuffer derive(const std::span<const std::uint8_t> isk, const std::string_view label)
{
    std::string hash = xnote::server::e2e::hmac_sha512(isk, label);
    xnote::crypto::SecureBuffer key = xnote::crypto::SecureBuffer::from(xnote::server::e2e::as_bytes(hash).first(xnote::server::e2e::KEY_SIZE));

    OPENSSL_cleanse(hash.data(), hash.size());
    return key;
}

std::uint8_t* writable(std::string& text, const std::size_t offset)
{
    return reinterpret_cast<std::uint8_t*>(text.data()) + offset;
}

} // namespace

/* ------------------------------- Replay -------------------------------- */

bool xnote::server::e2e::Replay::accept(const std::uint64_t sequence)
{
    if (sequence == 0) return false;
    if (sequence > this->_last) {
        const std::uint64_t ahead = sequence - this->_last;

        this->_seen = (ahead >= 64 ? 0 : this->_seen << ahead) | 1;
        this->_last = sequence;
        return true;
    }
    const std::uint64_t behind = this->_last - sequence;

    if (behind >= 64 || (this->_seen & (1ULL << behind))) return false;
    this->_seen |= 1ULL << behind;
    return true;
}

/* ------------------------------- Frames -------------------------------- */

xnote::server::e2e::LinkKeys xnote::server::e2e::link_keys(const std::span<const std::uint8_t> isk)
{
    return {derive(isk, "xnote c2s"), derive(isk, "xnote s2c")};
}

std::string xnote::server::e2e::seal(const std::span<const std::uint8_t> key, const std::string_view aad, const std::string_view plain)
{
    std::string wire(xnote::server::e2e::NONCE_SIZE + plain.size() + xnote::server::e2e::MAC_SIZE, '\0');

    if (key.size() != xnote::server::e2e::KEY_SIZE) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidSize, "frame key");
    xnote::crypto::random::fill({writable(wire, 0), xnote::server::e2e::NONCE_SIZE});
    crypto_aead_lock(writable(wire, xnote::server::e2e::NONCE_SIZE), writable(wire, xnote::server::e2e::NONCE_SIZE + plain.size()), key.data(), writable(wire, 0),
        reinterpret_cast<const std::uint8_t*>(aad.data()), aad.size(), reinterpret_cast<const std::uint8_t*>(plain.data()), plain.size());
    return wire;
}

std::optional<xnote::crypto::SecureBuffer> xnote::server::e2e::open(const std::span<const std::uint8_t> key, const std::string_view aad, const std::string_view wire)
{
    if (key.size() != xnote::server::e2e::KEY_SIZE || wire.size() < xnote::server::e2e::NONCE_SIZE + xnote::server::e2e::MAC_SIZE) return std::nullopt;

    const std::uint8_t* bytes = reinterpret_cast<const std::uint8_t*>(wire.data());
    const std::size_t size = wire.size() - xnote::server::e2e::NONCE_SIZE - xnote::server::e2e::MAC_SIZE;
    xnote::crypto::SecureBuffer plain(size);

    if (crypto_aead_unlock(plain.span().data(), bytes + xnote::server::e2e::NONCE_SIZE + size, key.data(), bytes, reinterpret_cast<const std::uint8_t*>(aad.data()), aad.size(),
        bytes + xnote::server::e2e::NONCE_SIZE, size) != 0) return std::nullopt;
    return plain;
}

std::string xnote::server::e2e::to_base64(const std::string_view bytes)
{
    const utils::smanip::codec::Base64Codec codec;

    return codec.encode(std::string(bytes));
}

std::optional<std::string> xnote::server::e2e::from_base64(const std::string_view text)
{
    const utils::smanip::codec::Base64Codec codec;

    if (text.size() % 4 != 0) return std::nullopt;
    try {
        return codec.decode(std::string(text));
    } catch (const utils::exception::IException&) {
        return std::nullopt;
    }
}
