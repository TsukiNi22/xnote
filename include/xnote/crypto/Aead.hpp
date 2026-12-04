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
##  @file Aead.hpp

File Description:
##  AES-256-GCM with 96-bit nonces: raw and sealed forms
\**************************************************************/

#ifndef AEAD_H
    #define AEAD_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>  // _hot, _nodiscard
    #include "SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include "CryptoType.hpp"   // xnote::crypto::NONCE_SIZE, xnote::crypto::TAG_SIZE
    #include <cstdint>          // std::uint8_t
    #include <vector>           // std::vector
    #include <span>             // std::span

namespace xnote::crypto::aead { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// AES-256-GCM (OpenSSL EVP): key of KEY_SIZE bytes (CryptoInvalidKey), 96-bit nonce, 128-bit tag

/* raw (caller nonce: test vectors, envelope records) */
_hot void encrypt(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t, xnote::crypto::NONCE_SIZE> nonce, const std::span<const std::uint8_t> aad, const std::span<const std::uint8_t> plain, const std::span<std::uint8_t> cipher, const std::span<std::uint8_t, xnote::crypto::TAG_SIZE> tag); // cipher.size() == plain.size() (CryptoInvalidSize), in place allowed
_hot void decrypt(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t, xnote::crypto::NONCE_SIZE> nonce, const std::span<const std::uint8_t> aad, const std::span<const std::uint8_t> cipher, const std::span<const std::uint8_t, xnote::crypto::TAG_SIZE> tag, const std::span<std::uint8_t> plain); // CryptoAuthFailed (plain wiped), in place allowed

/* sealed (random nonce): nonce || cipher || tag */
_hot _nodiscard std::vector<std::uint8_t> seal(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> plain, const std::span<const std::uint8_t> aad = {}); // key slots, small values
_hot _nodiscard xnote::crypto::SecureBuffer open(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> sealed, const std::span<const std::uint8_t> aad = {}); // CryptoTruncated, CryptoAuthFailed

} // namespace end
#endif /* AEAD_H */
