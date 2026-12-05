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
##  @file BasesBody.hpp

File Description:
##  Body of the unlock and create routes: the passphrases leave the raw text straight into SecureBuffer, the rest is parsed as JSON
\**************************************************************/

#ifndef BASESBODY_H
    #define BASESBODY_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                // _hot, _nodiscard
    #include "../crypto/SecureBuffer.hpp"     // xnote::crypto::SecureBuffer
    #include <string_view>                    // std::string_view
    #include <string>                         // std::string

namespace xnote::api { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// The raw body split in a body without secrets and the secrets themselves
struct BasesBodyParts {
    std::string redacted;                     // the JSON where each passphrase is "" (nothing secret left)
    xnote::crypto::SecureBuffer passphrase;   // top-level "passphrase", base64 decoded
    xnote::crypto::SecureBuffer duress;       // "duress.passphrase", base64 decoded
    bool hasPassphrase = false;
    bool hasDuress = false;
};

//----------------------------------------------------------------//
/* CLASS */

class BasesBody {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static xnote::api::BasesBodyParts split(const std::string_view raw); // ApiBadRequest (not JSON text we can scan), InstallInvalidPassphrase (not base64, empty or over 1024 bytes after decoding)
        _hot _nodiscard static xnote::crypto::SecureBuffer decode(const std::string_view base64); // RFC 4648 alphabet, padding optional; InstallInvalidPassphrase

        // ------------ Operator ---------- //
        BasesBody& operator=(const BasesBody& other) = delete;
        BasesBody& operator=(BasesBody&& other) = delete;

        // ---------- Constructor --------- //
        BasesBody() = delete; // static helpers only

        BasesBody(const BasesBody& other) = delete;
        BasesBody(BasesBody&& other) = delete;

        // ----------- Destructor --------- //
        ~BasesBody() = default;
};

} // namespace end
#endif /* BASESBODY_H */
