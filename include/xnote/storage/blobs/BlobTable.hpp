/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file BlobTable.hpp

File Description:
##  The blobs table: rows, dedup lookup, references from the records
\**************************************************************/

#ifndef BLOBTABLE_H
    #define BLOBTABLE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>    // _hot, _cold, _nodiscard
    #include "../StorageType.hpp" // xnote::storage::Ref
    #include "BlobType.hpp"       // xnote::storage::blobs::Blob
    #include "../Base.hpp"        // xnote::storage::Base
    #include <string_view>        // std::string_view
    #include <optional>           // std::optional
    #include <cstdint>            // std::int64_t
    #include <string>             // std::string
    #include <set>                // std::set

namespace xnote::storage::blobs { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Migration 2 (ARCHITECTURE section 4 Blobs): blobs (id TEXT PRIMARY KEY, size, mime, hash TEXT UNIQUE (hex), created); the type is derived from the mime.
// Runs on the base worker (a job: Repository gives its Base, hook of phase 2); no file access
class BlobTable {
    private:
        xnote::storage::Base& _base;

    public:
        // ---------- Pre-Function -------- //
        _hot void insert(const xnote::storage::blobs::Draft& draft, const std::int64_t created); // StorageReadOnly, StorageConflict (hash already there: the caller reads findByHash)
        _hot _nodiscard std::optional<xnote::storage::blobs::Blob> find(const std::string_view id) const; // nullopt = unknown
        _hot _nodiscard std::optional<xnote::storage::blobs::Blob> findByHash(const std::string_view hash) const; // dedup
        _hot bool remove(const std::string_view id); // the row only; true when it existed
        _hot _nodiscard std::set<std::string> ids(void) const; // every row (the sweep)
        _hot _nodiscard std::optional<xnote::storage::Ref> liveUser(const std::string_view id) const; // a record that is not deleted and holds this id in `blob` or `poster` (kind `media`): refuses the delete (StorageBlobInUse)
        _hot _nodiscard xnote::storage::blobs::Usage usage(void) const; // count and bytes of the rows, and meta `duress` (decoy or wipe) of this region
        _hot _nodiscard std::vector<xnote::storage::blobs::Blob> unused(const std::int64_t before) const; // rows created before `before` (unix ms) that no record (deleted ones included) and no revision snapshot mentions: the automatic sweep removes these

        // ------------ Operator ---------- //
        BlobTable& operator=(const BlobTable& other) = delete;
        BlobTable& operator=(BlobTable&& other) = delete;

        // ---------- Constructor --------- //
        explicit BlobTable(xnote::storage::Base& base): _base{base} { /* Nothing */ }; // the base stays open while the table lives
        BlobTable(const BlobTable& other) = delete;
        BlobTable(BlobTable&& other) = delete;

        // ----------- Destructor --------- //
        ~BlobTable() = default;
};

} // namespace end
#endif /* BLOBTABLE_H */
