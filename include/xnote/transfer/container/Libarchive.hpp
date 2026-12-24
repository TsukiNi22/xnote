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
##  @file Libarchive.hpp

File Description:
##  Zip and tar through libarchive
\**************************************************************/

#ifndef LIBARCHIVE_H
    #define LIBARCHIVE_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/transfer/container/Container.hpp" // xnote::transfer::container::Type, File
    #include "xnote/crypto/SecureBuffer.hpp"          // xnote::crypto::SecureBuffer
    #include <cstdint>                                // std::uint8_t
    #include <vector>                                 // std::vector
    #include <span>                                   // std::span

namespace xnote::transfer::container::archive { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// zip, tar.gz and tar.zst through libarchive; the only file of xnote that includes it
_cold _nodiscard xnote::crypto::SecureBuffer write(const std::vector<xnote::transfer::File>& files, const xnote::transfer::container::Type type, const int level, const xnote::crypto::SecureBuffer* password);
_cold _nodiscard std::vector<xnote::transfer::File> read(const std::span<const std::uint8_t> bytes, const xnote::crypto::SecureBuffer* password); // unsafe entry names refused, size and count capped

} // namespace end
#endif /* LIBARCHIVE_H */
