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
##  @file IRecordStore.hpp

File Description:
##  Interface of the records of one base seen by the routes: the real one runs on the base worker, the tests use a fake
\**************************************************************/

#ifndef IRECORDSTORE_H
    #define IRECORDSTORE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _hot, _nodiscard
    #include "../storage/StorageType.hpp"    // xnote::storage::Record, Query, Page, Change, Author
    #include <functional>                    // std::function
    #include <optional>                      // std::optional
    #include <string>                        // std::string
    #include <vector>                        // std::vector

namespace xnote::api { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Every call blocks until the base answered and throws libutils exceptions (StorageConflict, StorageNotFound...)
class IRecordStore {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard virtual std::optional<xnote::storage::Record> get(const std::string& kind, const std::string& id) const = 0; // deleted records included
        _hot _nodiscard virtual xnote::storage::Page list(const xnote::storage::Query& query) const = 0; // records, next cursor, change number
        _hot virtual xnote::storage::Record create(const std::string& kind, const std::string& id, const std::string& data, const xnote::storage::Author& author) = 0; // id empty = the base picks it, else StorageConflict when taken
        _hot virtual xnote::storage::Record update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op = xnote::storage::Op::Update) = 0; // StorageConflict when rev is not the current one; op Revert: a restore of a deleted record is allowed
        _hot virtual xnote::storage::Record remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author) = 0; // the deleted record (its revision is the one of the deletion)
        _cold virtual void setListener(std::function<void(const xnote::storage::Change&)> listener) = 0; // after each committed write, on any thread

        // ------------ Function ---------- //
        _hot _nodiscard virtual std::vector<xnote::storage::Edge> getBacklinks(_unused const xnote::storage::Ref& to) const {return {};}; // the edges that point at this record (none for a store that keeps no edges)

        // ------------ Operator ---------- //
        IRecordStore& operator=(const IRecordStore& other) = delete;
        IRecordStore& operator=(IRecordStore&& other) = delete;

        // ---------- Constructor --------- //
        IRecordStore() = default;

        IRecordStore(const IRecordStore& other) = delete;
        IRecordStore(IRecordStore&& other) = delete;

        // ----------- Destructor --------- //
        virtual ~IRecordStore() = default;
};

} // namespace end
#endif /* IRECORDSTORE_H */
