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
##  @file Container.hpp

File Description:
##  Archives of an export: zip, 7z, tar
\**************************************************************/

#ifndef CONTAINER_H
    #define CONTAINER_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/transfer/TransferType.hpp" // xnote::transfer::File
    #include "xnote/crypto/SecureBuffer.hpp"   // xnote::crypto::SecureBuffer
    #include <string_view>                     // std::string_view
    #include <cstdint>                         // std::uint8_t
    #include <string>                          // std::string
    #include <vector>                          // std::vector
    #include <span>                            // std::span

namespace xnote::transfer::container { // namespace start
//----------------------------------------------------------------//
/* ENUM, STRUCT */

enum class Type {
    Plain, // the file as it is (one file only, else zip)
    Zip,   // AES-256 when a password is given
    SevenZip, // LZMA2, AES-256 and encrypted names when a password is given
    TarGz, // encrypted: .tar.gz.enc
    TarZst // encrypted: .tar.zst.enc
};

struct Options {
    xnote::transfer::container::Type type = xnote::transfer::container::Type::Plain;
    int level = 6; // 0 (store) to 9
    const xnote::crypto::SecureBuffer* password = nullptr; // nullptr or empty: no encryption
    std::string name = "xnote-export"; // base name of the produced file
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard xnote::transfer::container::Type typeOf(const std::string_view name); // plain, zip, 7z, tar.gz, tar.zst; TransferUnsupported
_cold _nodiscard xnote::transfer::File pack(std::vector<xnote::transfer::File> files, const xnote::transfer::container::Options& options);
// The files of an archive or of an encrypted file; anything else is returned as one file (named as given)
_cold _nodiscard std::vector<xnote::transfer::File> unpack(xnote::transfer::File file, const xnote::crypto::SecureBuffer* password);
_cold _nodiscard bool safeName(const std::string_view name); // relative, no "..", no drive: an entry name that may be trusted

} // namespace end
#endif /* CONTAINER_H */
