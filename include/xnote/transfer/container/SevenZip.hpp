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
##  @file SevenZip.hpp

File Description:
##  7z with AES-256 and encrypted names
\**************************************************************/

#ifndef SEVENZIP_H
    #define SEVENZIP_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/transfer/TransferType.hpp" // xnote::transfer::File
    #include "xnote/crypto/SecureBuffer.hpp"   // xnote::crypto::SecureBuffer
    #include <cstdint>                         // std::uint8_t
    #include <vector>                          // std::vector
    #include <span>                            // std::span

namespace xnote::transfer::container::sevenzip { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// xnote's own 7z writer and reader, from the public format description: LZMA2 by liblzma, AES-256-CBC and SHA-256 by
// OpenSSL (the 7zAES scheme: 2^19 rounds of SHA-256 over salt, UTF-16LE password and counter). A password also encrypts
// the header (the names). Read: folders of a linear chain of Copy, LZMA, LZMA2 and AES coders
_cold _nodiscard xnote::crypto::SecureBuffer write(const std::vector<xnote::transfer::File>& files, const int level, const xnote::crypto::SecureBuffer* password);
_cold _nodiscard std::vector<xnote::transfer::File> read(const std::span<const std::uint8_t> bytes, const xnote::crypto::SecureBuffer* password); // TransferInvalidFile, TransferUnsupported, TransferPasswordRequired, TransferWrongPassword

} // namespace end
#endif /* SEVENZIP_H */
