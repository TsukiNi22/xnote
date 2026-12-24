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
##  @file Sealed.hpp

File Description:
##  The password protected file of xnote
\**************************************************************/

#ifndef SEALED_H
    #define SEALED_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include "xnote/crypto/CryptoType.hpp"   // xnote::crypto::Argon2Params
    #include <cstdint>                       // std::uint8_t
    #include <vector>                        // std::vector
    #include <span>                          // std::span

namespace xnote::transfer::container { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// The password protected file of xnote (.enc and .xnbak): magic, salt, Argon2id parameters, then an envelope stream
// (crypto/Envelope.hpp) authenticated with the header
_cold _nodiscard bool isSealed(const std::span<const std::uint8_t> bytes);
_cold _nodiscard std::vector<std::uint8_t> seal(const std::span<const std::uint8_t> plain, const xnote::crypto::SecureBuffer& password, const xnote::crypto::Argon2Params& params = {});
_cold _nodiscard xnote::crypto::SecureBuffer unseal(const std::span<const std::uint8_t> bytes, const xnote::crypto::SecureBuffer& password); // TransferInvalidFile, TransferWrongPassword

} // namespace end
#endif /* SEALED_H */
