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
##  @file Aead.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/Random.hpp"
#include "xnote/crypto/Aead.hpp"
#include <x/security/crypto/aead.hpp>
#include <cstdint>
#include <cstddef>
#include <vector>
#include <string>
#include <span>

/* ------------------------------- helpers ------------------------------- */

namespace {

_noreturn void backend(const char* step)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoBackend, std::string("AES-256-GCM: ") + step);
}

void check_key(const xnote::crypto::SecureBuffer& key)
{
    if (key.size() != xnote::crypto::KEY_SIZE) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidKey, "key of " + std::to_string(key.size()) + " bytes");
}

void check_sizes(const std::size_t plain, const std::size_t sealed)
{
    if (sealed != plain + xnote::crypto::TAG_SIZE) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidSize, "sealed and plain sizes differ");
}

}

/* --------------------------------- raw --------------------------------- */

void xnote::crypto::aead::encrypt(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t, xnote::crypto::NONCE_SIZE> nonce, const std::span<const std::uint8_t> aad, const std::span<const std::uint8_t> plain, const std::span<std::uint8_t> sealed)
{
    check_key(key);
    check_sizes(plain.size(), sealed.size());
    try {
        x::security::aead_seal(std::as_bytes(key.span()), std::as_bytes(nonce), std::as_bytes(aad), std::as_bytes(plain), std::as_writable_bytes(sealed));
    } catch (const utils::exception::IException&) {
        backend("encrypt");
    }
}

void xnote::crypto::aead::decrypt(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t, xnote::crypto::NONCE_SIZE> nonce, const std::span<const std::uint8_t> aad, const std::span<const std::uint8_t> sealed, const std::span<std::uint8_t> plain)
{
    bool opened = false;

    check_key(key);
    check_sizes(plain.size(), sealed.size());
    try {
        opened = x::security::aead_open(std::as_bytes(key.span()), std::as_bytes(nonce), std::as_bytes(aad), std::as_bytes(sealed), std::as_writable_bytes(plain));
    } catch (const utils::exception::IException&) {
        backend("decrypt");
    }
    if (!opened) // libx wiped the plain text
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoAuthFailed);
}

/* -------------------------------- sealed ------------------------------- */

std::vector<std::uint8_t> xnote::crypto::aead::seal(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> plain, const std::span<const std::uint8_t> aad)
{
    std::vector<std::uint8_t> sealed(xnote::crypto::NONCE_SIZE + plain.size() + xnote::crypto::TAG_SIZE);
    const std::span<std::uint8_t> out(sealed);

    check_key(key);
    xnote::crypto::random::fill(out.first<xnote::crypto::NONCE_SIZE>());
    xnote::crypto::aead::encrypt(key, out.first<xnote::crypto::NONCE_SIZE>(), aad, plain, out.subspan(xnote::crypto::NONCE_SIZE));
    return sealed;
}

xnote::crypto::SecureBuffer xnote::crypto::aead::open(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> sealed, const std::span<const std::uint8_t> aad)
{
    xnote::crypto::SecureBuffer plain;

    check_key(key);
    if (sealed.size() < xnote::crypto::NONCE_SIZE + xnote::crypto::TAG_SIZE) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoTruncated, std::to_string(sealed.size()) + " bytes");
    plain.resize(sealed.size() - xnote::crypto::NONCE_SIZE - xnote::crypto::TAG_SIZE);
    xnote::crypto::aead::decrypt(key, sealed.first<xnote::crypto::NONCE_SIZE>(), aad, sealed.subspan(xnote::crypto::NONCE_SIZE), plain.span());
    return plain;
}
