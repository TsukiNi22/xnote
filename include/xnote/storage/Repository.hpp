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
##  @file Repository.hpp

File Description:
##  Records of a base: create, read, list, update, delete, history, revert, edges
\**************************************************************/

#ifndef REPOSITORY_H
    #define REPOSITORY_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include "StorageType.hpp" // xnote::storage::Record, Revision, Ref, Edge, Query, Page, Change, Author
    #include "Base.hpp"        // xnote::storage::Base
    #include <functional>      // std::function
    #include <optional>        // std::optional
    #include <cstdint>         // std::uint64_t
    #include <cstddef>         // std::size_t
    #include <string>          // std::string
    #include <vector>          // std::vector

namespace xnote::storage { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Document store on an open base: every write is one transaction, adds a revision and queues a change
class Repository {
    private:
        xnote::storage::Base& _base;
        std::vector<xnote::storage::Change> _changes; // committed writes not taken yet (SSE)

    public:
        // ---------- Pre-Function -------- //
        /* records (kind + id: StorageInvalidKind, StorageInvalidId) */
        _hot xnote::storage::Record create(const std::string& kind, const std::string& data, const xnote::storage::Author& author, const std::string& id = ""); // id empty = a new ULID; StorageConflict when taken, StorageInvalidJson
        _hot _nodiscard std::optional<xnote::storage::Record> get(const std::string& kind, const std::string& id) const; // deleted records included
        _hot _nodiscard xnote::storage::Page list(const xnote::storage::Query& query) const; // creation order, cursor pagination
        _hot xnote::storage::Record update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op = xnote::storage::Op::Update); // rev = the one read (StorageConflict otherwise), StorageNotFound; op Revert also takes a deleted record and brings it back
        _hot xnote::storage::Record remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author); // soft delete (new revision), rev = the one read

        _hot _nodiscard std::size_t count(const xnote::storage::Query& query) const; // the records `list` would give (cursor and limit ignored)
        _hot void batch(const std::function<void(void)>& writes, const std::string& quietKind = ""); // the writes of `writes` in one transaction (all or nothing: an exception rolls back everything); the changes of the records of `quietKind` are not queued

        /* history */
        _cold _nodiscard std::vector<xnote::storage::Revision> history(const std::string& kind, const std::string& id) const; // oldest first
        _cold xnote::storage::Record revert(const std::string& kind, const std::string& id, const std::uint64_t to, const xnote::storage::Author& author); // new revision with the data of revision `to` (undeletes)
        _cold std::size_t purge(const std::string& kind, const std::string& id, const std::uint64_t keep); // delete the revisions older than the `keep` last ones, return the count

        /* edges */
        _hot void setEdges(const xnote::storage::Ref& from, const std::string& kind, const std::vector<xnote::storage::Ref>& to); // replace the edges of this kind from `from`
        _hot _nodiscard std::vector<xnote::storage::Edge> getEdges(const xnote::storage::Ref& from) const;
        _hot _nodiscard std::vector<xnote::storage::Edge> getBacklinks(const xnote::storage::Ref& to) const;

        /* changes */
        _hot _nodiscard std::uint64_t getChangeNumber(void) const; // +1 per committed write, kept in the base
        _hot _nodiscard std::vector<xnote::storage::Change> takeChanges(void); // the committed writes since the last call

        // ------------ Operator ---------- //
        Repository& operator=(const Repository& other) = delete;
        Repository& operator=(Repository&& other) = delete;

        // ---------- Constructor --------- //
        Repository(xnote::storage::Base& base): _base{base} { /* Nothing */ }; // the base stays open while the repository lives

        Repository(const Repository& other) = delete;
        Repository(Repository&& other) = delete;

        // ----------- Destructor --------- //
        ~Repository() = default;
};

} // namespace end
#endif /* REPOSITORY_H */
