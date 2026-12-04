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
    #include "StorageType.hpp" // xnote::storage::Record, Revision, Edge, Query, Change, Author
    #include "Base.hpp"        // xnote::storage::Base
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
        /* records */
        _hot xnote::storage::Record create(const std::string& kind, const std::string& data, const xnote::storage::Author& author); // StorageInvalidKind, StorageInvalidJson
        _hot _nodiscard std::optional<xnote::storage::Record> get(const std::string& id) const; // deleted records included
        _hot _nodiscard std::vector<xnote::storage::Record> list(const xnote::storage::Query& query) const; // sorted by id (creation time)
        _hot xnote::storage::Record update(const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author); // rev = the one read (StorageConflict otherwise)
        _hot void remove(const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author); // soft delete, rev = the one read

        /* history */
        _cold _nodiscard std::vector<xnote::storage::Revision> history(const std::string& id) const; // oldest first
        _cold xnote::storage::Record revert(const std::string& id, const std::uint64_t to, const xnote::storage::Author& author); // new revision with the data of revision `to`
        _cold std::size_t purge(const std::string& id, const std::uint64_t keep); // delete the revisions older than the `keep` last ones, return the count

        /* edges */
        _hot void setEdges(const std::string& from, const std::string& kind, const std::vector<std::string>& to); // replace the edges of this kind from `from`
        _hot _nodiscard std::vector<xnote::storage::Edge> getEdges(const std::string& from) const;
        _hot _nodiscard std::vector<xnote::storage::Edge> getBacklinks(const std::string& to) const;

        /* changes */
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
