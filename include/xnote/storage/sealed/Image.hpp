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
##  @file Image.hpp

File Description:
##  In-memory SQLite connection of a sealed base
\**************************************************************/

#ifndef IMAGE_H
    #define IMAGE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                  // _cold, _hot, _nodiscard
    #include "../../crypto/SecureBuffer.hpp"    // xnote::crypto::SecureBuffer
    #include <cstdint>                          // std::uint8_t, std::int64_t
    #include <span>                             // std::span

//----------------------------------------------------------------//
/* STRUCT */

struct sqlite3;

namespace xnote::storage::sealed::image { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard sqlite3* create(void); // empty in-memory database with the pragmas of a sealed base (StorageSql)
_cold _nodiscard sqlite3* open(xnote::crypto::SecureBuffer&& image, const bool read_only); // copied into a block of the zeroing allocator, the buffer wiped, then sqlite3_deserialize (StorageBaseInvalid, StorageSql)
_cold void configure(sqlite3* db); // secure_delete, temp_store and journal_mode MEMORY, mmap_size 0, foreign_keys, trusted_schema OFF
_hot _nodiscard std::span<const std::uint8_t> view(sqlite3* db); // sqlite3_serialize without a copy: valid until the next statement (StorageSql, StorageTooLarge)
_hot _nodiscard std::int64_t changes(sqlite3* db) noexcept; // sqlite3_total_changes64: a save is due when it moved

} // namespace end

#endif /* IMAGE_H */
