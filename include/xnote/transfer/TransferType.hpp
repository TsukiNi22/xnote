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
##  @file TransferType.hpp

File Description:
##  Common types of the exports and imports
\**************************************************************/

#ifndef TRANSFERTYPE_H
    #define TRANSFERTYPE_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard

    /* type */
    #include "xnote/crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include "xnote/storage/StorageType.hpp" // xnote::storage::Record
    #include <string_view>                   // std::string_view
    #include <cstdint>                       // std::uint8_t
    #include <string>                        // std::string
    #include <vector>                        // std::vector
    #include <span>                          // std::span

namespace xnote::transfer { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// A named file of an export or of an import: the content may hold secrets, so it lives in a SecureBuffer
struct File {
    std::string name; // relative path inside an archive, or the download name
    xnote::crypto::SecureBuffer bytes;
};

struct Attachment {
    std::string id; // blob id
    std::string mime;
    xnote::crypto::SecureBuffer bytes;
};

// The content of one base, the common model of every export and import
struct Dataset {
    std::string mode; // notebook, vault, profiler
    std::string name;
    std::vector<xnote::storage::Record> records;
    std::vector<xnote::transfer::Attachment> attachments;
    std::vector<std::string> warnings; // what a format could not keep
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard xnote::transfer::File makeFile(const std::string_view name, const std::string_view text);
_cold _nodiscard const std::vector<std::string>& kindsOf(const std::string_view mode); // record kinds of a mode, empty for an unknown one

// ----------- Function ----------- //
_hot _nodiscard inline std::string_view textOf(const xnote::crypto::SecureBuffer& bytes)  {return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};};
_hot _nodiscard inline std::span<const std::uint8_t> bytesOf(const std::string_view text) {return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};};

} // namespace end
#endif /* TRANSFERTYPE_H */
