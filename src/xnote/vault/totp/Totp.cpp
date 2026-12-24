/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Totp.cpp

File Description:
##  TOTP codes (RFC 6238)
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/vault/totp/Totp.hpp"
#include <openssl/hmac.h>
#include <openssl/evp.h>
#include <array>

std::optional<xnote::vault::totp::Algorithm> xnote::vault::totp::algorithm(const std::string_view name)
{
    if (name == "SHA1") return xnote::vault::totp::Algorithm::Sha1;
    if (name == "SHA256") return xnote::vault::totp::Algorithm::Sha256;
    if (name == "SHA512") return xnote::vault::totp::Algorithm::Sha512;
    return std::nullopt;
}

std::optional<xnote::crypto::SecureBuffer> xnote::vault::totp::seed(const std::string_view base32)
{
    xnote::crypto::SecureBuffer out;
    std::uint32_t pending = 0;
    unsigned bits = 0;

    out.reserve(base32.size() * 5 / 8 + 1);
    for (const char c: base32) {
        std::uint32_t value = 0;

        if (c == ' ' || c == '=' || c == '-') continue;
        if (c >= 'A' && c <= 'Z') value = static_cast<std::uint32_t>(c - 'A');
        else if (c >= 'a' && c <= 'z') value = static_cast<std::uint32_t>(c - 'a');
        else if (c >= '2' && c <= '7') value = static_cast<std::uint32_t>(c - '2') + 26;
        else return std::nullopt;
        pending = (pending << 5) | value;
        bits += 5;
        if (bits < 8) continue;
        bits -= 8;
        const std::uint8_t byte = static_cast<std::uint8_t>(pending >> bits);

        out.append(std::span<const std::uint8_t>(&byte, 1));
    }
    if (out.empty()) return std::nullopt;
    return out;
}

std::string xnote::vault::totp::code(const xnote::crypto::SecureBuffer& key, const std::int64_t unixSeconds, const unsigned digits, const unsigned period, const xnote::vault::totp::Algorithm algorithm)
{
    const EVP_MD* md = algorithm == xnote::vault::totp::Algorithm::Sha1 ? EVP_sha1() : algorithm == xnote::vault::totp::Algorithm::Sha256 ? EVP_sha256() : EVP_sha512();
    const std::uint64_t counter = static_cast<std::uint64_t>(unixSeconds) / period;
    std::array<std::uint8_t, 8> message{};
    std::array<std::uint8_t, EVP_MAX_MD_SIZE> digest{};
    unsigned int size = 0;
    std::uint64_t modulus = 1;

    for (std::size_t i = 0; i < message.size(); ++i)
        message[i] = static_cast<std::uint8_t>(counter >> (8 * (message.size() - 1 - i)));
    if (HMAC(md, key.data(), static_cast<int>(key.size()), message.data(), message.size(), digest.data(), &size) == nullptr)
        throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultCryptoFailure, "HMAC");
    const std::size_t offset = digest[size - 1] & 0x0F;
    const std::uint32_t binary = (static_cast<std::uint32_t>(digest[offset] & 0x7F) << 24) | (static_cast<std::uint32_t>(digest[offset + 1]) << 16)
        | (static_cast<std::uint32_t>(digest[offset + 2]) << 8) | static_cast<std::uint32_t>(digest[offset + 3]);

    xnote::crypto::memory::wipe(digest.data(), digest.size());
    for (unsigned i = 0; i < digits; ++i)
        modulus *= 10;
    std::string out = std::to_string(binary % modulus);

    out.insert(0, digits - out.size(), '0');
    return out;
}
