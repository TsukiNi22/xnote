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
##  @file Formats.hpp

File Description:
##  Vault formats of other password managers
\**************************************************************/

#ifndef FORMATS_H
    #define FORMATS_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/transfer/vault/Item.hpp" // xnote::transfer::vault::Item
    #include "xnote/crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include <string_view>                   // std::string_view
    #include <string>                        // std::string
    #include <vector>                        // std::vector

// The text formats of the other password managers. The readers throw TransferInvalidFile; the messages never hold a value
namespace xnote::transfer::vault::csv { // namespace start
_cold _nodiscard std::vector<std::vector<std::string>> rows(const std::string_view text); // RFC 4180, the BOM skipped
_cold _nodiscard std::string line(const std::vector<std::string>& cells); // quoted when needed, ends with CRLF
_cold _nodiscard std::vector<xnote::transfer::vault::Item> read(const std::string_view text); // columns found by their header (Chrome, Firefox, Bitwarden, KeePass, xnote)
_cold _nodiscard std::string write(const std::vector<xnote::transfer::vault::Item>& items);
} // namespace end

namespace xnote::transfer::vault::bitwarden { // namespace start
_cold _nodiscard bool isEncrypted(const std::string_view text);
_cold _nodiscard std::vector<xnote::transfer::vault::Item> read(const std::string_view text, const xnote::crypto::SecureBuffer* password); // TransferPasswordRequired, TransferWrongPassword, TransferUnsupported (account restricted export)
_cold _nodiscard std::string write(const std::vector<xnote::transfer::vault::Item>& items, const xnote::crypto::SecureBuffer* password); // password: the password protected export (PBKDF2-SHA256, AES-256-CBC, HMAC)
} // namespace end

namespace xnote::transfer::vault::onepux { // namespace start
_cold _nodiscard std::vector<xnote::transfer::vault::Item> read(const std::string_view exportData); // the export.data member of a .1pux zip
_cold _nodiscard std::string write(const std::vector<xnote::transfer::vault::Item>& items);
} // namespace end

namespace xnote::transfer::vault::proton { // namespace start
_cold _nodiscard std::vector<xnote::transfer::vault::Item> read(const std::string_view text); // TransferUnsupported for an encrypted (PGP) export
_cold _nodiscard std::string write(const std::vector<xnote::transfer::vault::Item>& items);
} // namespace end

#endif /* FORMATS_H */
