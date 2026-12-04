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
##  @file Random.hpp

File Description:
##  Random bytes and numbers from the OpenSSL generator
\**************************************************************/

#ifndef RANDOM_H
    #define RANDOM_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>  // _hot, _nodiscard
    #include "SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include <cstdint>          // std::uint8_t, std::uint64_t
    #include <cstddef>          // std::size_t
    #include <vector>           // std::vector
    #include <span>             // std::span

namespace xnote::crypto::random { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// Every function draws from RAND_bytes (getrandom(2) / BCryptGenRandom), CryptoRandom when it fails
_hot void fill(const std::span<std::uint8_t> out);
_hot _nodiscard xnote::crypto::SecureBuffer secret(const std::size_t size); // keys and other secret bytes
_hot _nodiscard std::vector<std::uint8_t> bytes(const std::size_t size); // public bytes: nonces, salts, ids
_hot _nodiscard std::uint64_t uniform(const std::uint64_t bound); // in [0, bound) without modulo bias (CryptoInvalidSize when bound = 0)

} // namespace end
#endif /* RANDOM_H */
