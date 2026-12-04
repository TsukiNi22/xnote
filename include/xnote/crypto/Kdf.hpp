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
##  @file Kdf.hpp

File Description:
##  Key derivation: Argon2id for passphrases, HKDF for sub-keys
\**************************************************************/

#ifndef KDF_H
    #define KDF_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>  // _hot, _cold, _nodiscard
    #include "SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include "CryptoType.hpp"   // xnote::crypto::Argon2Params, xnote::crypto::Digest, xnote::crypto::KEY_SIZE
    #include <cstdint>          // std::uint8_t
    #include <cstddef>          // std::size_t
    #include <span>             // std::span

namespace xnote::crypto::kdf { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

/* passphrase key: Argon2id (RFC 9106, OpenSSL EVP_KDF), one run at a time (internal lock: 64 MiB each) */
_cold void check(const xnote::crypto::Argon2Params& params); // limits of CryptoType.hpp, for parameters read from a file (CryptoInvalidParameters)
_cold _nodiscard xnote::crypto::SecureBuffer argon2id(const xnote::crypto::SecureBuffer& password, const std::span<const std::uint8_t> salt, const xnote::crypto::Argon2Params& params = {}, const std::size_t length = xnote::crypto::KEY_SIZE, const std::span<const std::uint8_t> secret = {}, const std::span<const std::uint8_t> ad = {}); // salt of 8+ bytes; secret (K) and ad (X) for the RFC vectors

/* sub-keys: HKDF (RFC 5869) */
_hot _nodiscard xnote::crypto::SecureBuffer hkdf(const xnote::crypto::SecureBuffer& ikm, const std::span<const std::uint8_t> salt, const std::span<const std::uint8_t> info, const std::size_t length = xnote::crypto::KEY_SIZE, const xnote::crypto::Digest digest = xnote::crypto::Digest::Sha512); // ex: blob key = hkdf(data key, {}, "blob:" + id)

} // namespace end
#endif /* KDF_H */
