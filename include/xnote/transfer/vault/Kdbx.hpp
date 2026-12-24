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
##  @file Kdbx.hpp

File Description:
##  KeePass KDBX 4 files
\**************************************************************/

#ifndef KDBX_H
    #define KDBX_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/transfer/vault/Item.hpp" // xnote::transfer::vault::Item
    #include "xnote/crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include <cstdint>                       // std::uint8_t
    #include <string>                        // std::string
    #include <vector>                        // std::vector
    #include <span>                          // std::span

namespace xnote::transfer::vault::kdbx { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// KeePass KDBX 4 with a password (no key file). Read: AES-256 or ChaCha20, AES-KDF, Argon2d or Argon2id, gzip. Write:
// AES-256, Argon2id, gzip, ChaCha20 protected values. Attachments and history are not carried
_cold _nodiscard bool isKdbx(const std::span<const std::uint8_t> bytes);
_cold _nodiscard std::vector<xnote::transfer::vault::Item> read(const std::span<const std::uint8_t> bytes, const xnote::crypto::SecureBuffer* password, std::vector<std::string>& warnings); // TransferInvalidFile, TransferUnsupported, TransferPasswordRequired, TransferWrongPassword
_cold _nodiscard xnote::crypto::SecureBuffer write(const std::vector<xnote::transfer::vault::Item>& items, const xnote::crypto::SecureBuffer& password); // TransferPasswordRequired (empty)

} // namespace end
#endif /* KDBX_H */
