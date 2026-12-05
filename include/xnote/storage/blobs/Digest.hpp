/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file Digest.hpp

File Description:
##  Streaming SHA-256 and HMAC-SHA-256 (the dedup hash of a blob)
\**************************************************************/

#ifndef DIGEST_H
    #define DIGEST_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _hot, _cold, _nodiscard
    #include "../../crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include "BlobType.hpp"                  // xnote::storage::blobs::HASH_SIZE
    #include <cstdint>                       // std::uint8_t
    #include <memory>                        // std::unique_ptr
    #include <string>                        // std::string
    #include <span>                          // std::span

namespace xnote::storage::blobs { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// OpenSSL EVP (no hash exists in crypto/ yet: to move there when 6.B adds one). Key given = HMAC-SHA-256, else SHA-256.
// Tested against the RFC 4231 and FIPS 180 vectors
class Digest {
    private:
        struct Impl; // EVP_MD_CTX / EVP_MAC_CTX, in the .cpp
        std::unique_ptr<xnote::storage::blobs::Digest::Impl> _impl;

    public:
        // ---------- Pre-Function -------- //
        _hot void update(const std::span<const std::uint8_t> bytes); // CryptoInvalidState after finish
        _hot _nodiscard std::string finish(void); // HASH_SIZE raw bytes; once

        // ------------ Operator ---------- //
        Digest& operator=(const Digest& other) = delete;
        Digest& operator=(Digest&& other) = delete;

        // ---------- Constructor --------- //
        Digest(void); // SHA-256 (Open base)
        explicit Digest(const xnote::crypto::SecureBuffer& key); // HMAC-SHA-256 (sealed base: key = dedup key)
        Digest(const Digest& other) = delete;
        Digest(Digest&& other) = delete;

        // ----------- Destructor --------- //
        ~Digest() noexcept; // wipe the context
};

} // namespace end
#endif /* DIGEST_H */
