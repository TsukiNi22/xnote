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
##  @file IRecords.hpp

File Description:
##  Records and edges the Notebook works on (implemented by storage::Repository, faked in the tests)
\**************************************************************/

#ifndef IRECORDS_H
    #define IRECORDS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include "xnote/storage/StorageType.hpp" // xnote::storage::Record, Edge, Query, Author
    #include <functional>                    // std::function
    #include <optional>                      // std::optional
    #include <cstdint>                       // std::uint64_t
    #include <string>                        // std::string
    #include <vector>                        // std::vector

namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// The part of storage::Repository the Notebook uses: same names, same errors
class IRecords {
    public:
        // ---------- Pre-Function -------- //
        virtual xnote::storage::Record create(const std::string& kind, const std::string& data, const xnote::storage::Author& author, const std::string& id) = 0;
        virtual std::optional<xnote::storage::Record> get(const std::string& kind, const std::string& id) const = 0; // deleted records included
        virtual xnote::storage::Page list(const xnote::storage::Query& query) const = 0;
        virtual xnote::storage::Record update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op = xnote::storage::Op::Update) = 0;
        virtual xnote::storage::Record remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author) = 0;
        virtual void setEdges(const xnote::storage::Ref& from, const std::string& kind, const std::vector<xnote::storage::Ref>& to) = 0; // replace the edges of this kind
        virtual std::vector<xnote::storage::Edge> getBacklinks(const xnote::storage::Ref& to) const = 0;
        virtual std::vector<xnote::storage::Edge> getEdges(const xnote::storage::Ref& from) const = 0;

        // ------------ Function ---------- //
        virtual std::size_t count(const xnote::storage::Query& query) const // the records `list` would give (cursor and limit ignored); a slow default over `list`
        {
            xnote::storage::Query page = query;
            std::size_t total = 0;

            page.limit = 1000;
            page.cursor.clear();
            for (;;) {
                const xnote::storage::Page one = this->list(page);

                total += one.records.size();
                if (one.next.empty()) return total;
                page.cursor = one.next;
            }
        }
        virtual void batch(const std::function<void(void)>& writes, const std::string& quietKind) // the writes in one transaction, all or nothing; the changes of the records of `quietKind` are not queued. The default runs them one by one
        {
            (void)quietKind;
            writes();
        }

        // ------------ Operator ---------- //
        IRecords& operator=(const IRecords& other) = delete;
        IRecords& operator=(IRecords&& other) = delete;

        // ---------- Constructor --------- //
        IRecords() = default;
        IRecords(const IRecords& other) = delete;
        IRecords(IRecords&& other) = delete;

        // ----------- Destructor --------- //
        virtual ~IRecords() = default;
};

} // namespace end
#endif /* IRECORDS_H */
