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
##  @file History.hpp
File Description:
##  History reads and the purge of a base: edges, one revision, the trash, revisions and deleted records removed for good, compaction
\**************************************************************/
#ifndef HISTORY_H
    #define HISTORY_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include "StorageType.hpp" // xnote::storage::Revision, Edge, Author
    #include "Base.hpp"        // xnote::storage::Base
    #include <optional>        // std::optional
    #include <cstdint>         // std::uint64_t, std::int64_t
    #include <cstddef>         // std::size_t
    #include <string>          // std::string
    #include <vector>          // std::vector

namespace xnote::storage { // namespace start

//----------------------------------------------------------------//
/* STRUCT */

// A deleted record: its last data and who deleted it
struct Trashed {
    std::string kind;
    std::string id;
    std::uint64_t rev = 0; // revision of the deletion
    std::int64_t date = 0; // unix time (ms) of the deletion
    xnote::storage::Author author;
    std::string data; // the data it had before the deletion
};

// What a purge removes: exactly one of `before` / `keep`
struct PurgeSpec {
    std::int64_t before = 0;  // delete the revisions dated before (unix ms), 0 = not used
    std::uint64_t keep = 0;   // or keep this many newest revisions of each record, 0 = not used
    std::vector<std::string> kinds; // only these kinds (empty: all)
    bool trash = false;       // also erase the deleted records (before `before`, all with `keep`)
};

struct PurgeCount {
    std::uint64_t revisions = 0;
    std::uint64_t records = 0;
};

//----------------------------------------------------------------//
/* CLASS */

// Works on the connection of a base through its handle: use it on the base worker thread. The latest revision of every record
// stays, and for a deleted record the latest one before its deletion (so it can still be restored), unless the trash is erased
class History {
    private:
        const xnote::storage::Base& _base;

    public:
        // ---------- Pre-Function -------- //
        /* reads */
        _hot _nodiscard std::vector<xnote::storage::Edge> listEdges(void) const; // every edge of the table
        _cold _nodiscard std::optional<xnote::storage::Revision> getRevision(const std::string& kind, const std::string& id, const std::uint64_t rev) const; // StorageNotFound when the record does not exist, nullopt when the revision is not in the history
        _cold _nodiscard std::vector<xnote::storage::Trashed> listDeleted(const std::string& kind) const; // newest deletion first, kind empty = every kind
        _cold _nodiscard xnote::storage::PurgeCount purgePlan(const xnote::storage::PurgeSpec& spec) const;
        _cold _nodiscard std::uint64_t fileSize(void) const; // base.xnote in bytes, 0 when it cannot be read
        _cold _nodiscard bool hasBackup(void) const; // base.prev
        /* writes (StorageReadOnly) */
        _cold std::size_t purgeRevisions(const xnote::storage::PurgeSpec& spec, const std::size_t batch); // removes at most `batch` revisions, returns how many
        _cold std::size_t purgeTrash(const xnote::storage::PurgeSpec& spec, const std::size_t batch); // erases at most `batch` deleted records with their revisions and outgoing edges, returns how many
        _cold void compact(void); // VACUUM, then for an Open base the WAL is truncated (a sealed base is saved by its worker once the connection is dirty)
        _cold bool removeBackup(void); // delete base.prev, true when it existed

        // ------------ Operator ---------- //
        History& operator=(const History& other) = delete;
        History& operator=(History&& other) = delete;

        // ---------- Constructor --------- //
        History(const xnote::storage::Base& base): _base{base} { /* Nothing */ }; // the base stays open while the history lives

        History(const History& other) = delete;
        History(History&& other) = delete;

        // ----------- Destructor --------- //
        ~History() = default;
};

} // namespace end

#endif /* HISTORY_H */
