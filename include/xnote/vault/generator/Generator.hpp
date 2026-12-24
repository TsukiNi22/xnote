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
##  @file Generator.hpp

File Description:
##  Passwords, passphrases, tokens and hashes
\**************************************************************/

#ifndef GENERATOR_H
    #define GENERATOR_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _hot, _nodiscard
    #include "xnote/crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include <string_view>                   // std::string_view
    #include <cstdint>                       // std::uint8_t
    #include <cstddef>                       // std::size_t
    #include <string>                        // std::string
    #include <vector>                        // std::vector
    #include <array>                         // std::array
    #include <span>                          // std::span

namespace xnote::vault::generator { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct PasswordOptions {
    std::size_t length = 20; // 4 to 128
    bool lower = true;
    bool upper = true;
    bool digits = true;
    bool symbols = true;
    std::string custom; // extra characters (ASCII), empty = none
    std::string exclude;
    bool avoidAmbiguous = false; // O0oIl1|
    bool noRepeat = false;
    std::array<std::size_t, 5> min = {1, 1, 1, 1, 1}; // lower, upper, digits, symbols, custom (0 to 32)
};

struct PassphraseOptions {
    std::size_t words = 5; // 3 to 12
    std::string separator = "-"; // 4 bytes at most
    bool capitalize = false;
    bool number = false; // two digits after one of the words
};

//----------------------------------------------------------------//
/* FUNCTION */

// Every draw comes from RAND_bytes (crypto::random). VaultInvalidGenerator on options out of their limits.
/* extra entropy (timings): HKDF-SHA-512 of it with OS random bytes, added to the DRBG; it never replaces the OS source */
_cold void mix(const std::span<const std::uint8_t> extra);
_cold _nodiscard xnote::crypto::SecureBuffer password(const xnote::vault::generator::PasswordOptions& options);
_cold _nodiscard xnote::crypto::SecureBuffer passphrase(const xnote::vault::generator::PassphraseOptions& options);
_cold _nodiscard xnote::crypto::SecureBuffer token(const std::size_t bytes, const std::string_view format); // 1 to 1024 bytes in hex, base64 or base32

/* hashes */
_cold _nodiscard std::string encode(const std::span<const std::uint8_t> bytes, const std::string_view format); // hex, base64, base32
// One algorithm (sha256, sha384, sha512, sha3-256, sha3-512, blake2b, blake3, argon2id) or a chain of 2 to 4 (without
// argon2id): each step hashes the digest of the one before
_cold _nodiscard std::string hash(const std::span<const std::uint8_t> input, const std::vector<std::string>& steps, const std::string_view format);

} // namespace end
#endif /* GENERATOR_H */
