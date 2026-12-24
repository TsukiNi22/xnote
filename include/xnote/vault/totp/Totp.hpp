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
##  @file Totp.hpp

File Description:
##  TOTP codes (RFC 6238)
\**************************************************************/

#ifndef TOTP_H
    #define TOTP_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _hot, _nodiscard
    #include "xnote/crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include <string_view>                   // std::string_view
    #include <optional>                      // std::optional
    #include <cstdint>                       // std::uint64_t, std::int64_t
    #include <string>                        // std::string

namespace xnote::vault::totp { // namespace start
//----------------------------------------------------------------//
/* ENUM */

enum class Algorithm { Sha1, Sha256, Sha512 };

//----------------------------------------------------------------//
/* FUNCTION */

/* RFC 6238 (TOTP) over RFC 4226 (HOTP) */
_cold _nodiscard std::optional<xnote::crypto::SecureBuffer> seed(const std::string_view base32); // RFC 4648, spaces and padding ignored; empty when not base32
_hot _nodiscard std::optional<xnote::vault::totp::Algorithm> algorithm(const std::string_view name); // SHA1, SHA256, SHA512
_hot _nodiscard std::string code(const xnote::crypto::SecureBuffer& key, const std::int64_t unixSeconds, const unsigned digits = 6, const unsigned period = 30, const xnote::vault::totp::Algorithm algorithm = xnote::vault::totp::Algorithm::Sha1); // VaultCryptoFailure

} // namespace end
#endif /* TOTP_H */
