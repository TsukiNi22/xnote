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
##  @file Entry.hpp

File Description:
##  Vault entry: checks, masking and reveal
\**************************************************************/

#ifndef ENTRY_H
    #define ENTRY_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _hot, _nodiscard
    #include "xnote/crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include <string_view>                   // std::string_view
    #include <string>                        // std::string

namespace xnote::vault::entry { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// A Vault entry: {type, title, folder, tags, expires, rotateEvery, fields: [{key, label, value, secret}], totp: {secret,
// digits, period, algo, issuer}, notes, noteHidden, ...}. Its secrets (the secret fields, the TOTP seed, a hidden note)
// leave the base through reveal only: every other answer carries the masked shape

_hot _nodiscard bool applies(const std::string_view mode, const std::string_view kind); // entries of a Vault base
_hot _nodiscard std::string redact(const std::string_view data); // secrets replaced by null + masked (+ len and verdicts)
// The data to store: checked, and the masked secrets of incoming taken back from previous (empty = a new entry).
// VaultInvalidEntry, the message never holds a value
_cold _nodiscard std::string merge(const std::string_view previous, const std::string_view incoming);
// One secret: a field key, "totp" (the base32 seed) or "notes"; VaultFieldNotFound
_cold _nodiscard xnote::crypto::SecureBuffer reveal(const std::string_view data, const std::string_view field);

} // namespace end
#endif /* ENTRY_H */
