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
##  @file Notebook.hpp

File Description:
##  Notebook mode: its record kinds and its service (pages, links, journal...)
\**************************************************************/

#ifndef NOTEBOOK_H
    #define NOTEBOOK_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                 // _cold, _hot, _nodiscard
    #include "xnote/notebook/NotebookType.hpp" // xnote::notebook::Backlink, TitleIndex
    #include "xnote/storage/StorageType.hpp"   // xnote::storage::Record, Author
    #include "xnote/notebook/IRecords.hpp"     // xnote::notebook::IRecords
    #include <string_view>                     // std::string_view
    #include <cstdint>                         // std::uint64_t
    #include <string>                          // std::string
    #include <vector>                          // std::vector

namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Service of the Notebook mode, on the records of an open base (ROADMAP task 1.E).
// Writes of the kinds of the mode go through it: the data is checked, then the [[links]] are kept as "link" edges
// (to = the id of the page, or the folded title while no page has it). Not thread safe: the caller serializes the writes.
class Notebook {
    private:
        xnote::notebook::IRecords& _records;

        // ----------- Function ----------- //
        _hot _nodiscard std::string defaultLang(void) const; // the language of a record that has none: author.lang of the content settings, "en"
        _hot _nodiscard xnote::notebook::TitleIndex index(void) const; // title (source and translations) or id of every live page -> id
        _hot void indexLinks(const xnote::storage::Record& record, const xnote::notebook::TitleIndex& titles); // rewrites the "link" edges of a record
        _hot _nodiscard std::vector<xnote::storage::Ref> targets(const std::string& id, const std::vector<std::string>& titles) const; // refs a link to this page can have: its id, the slug of each title
        _hot void relink(const std::vector<std::string>& titles, const std::string& id); // indexes again the sources that point at these titles or this id

    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static const std::vector<std::string_view>& kinds(void); // record kinds of the mode (ARCHITECTURE section 6)
        _cold _nodiscard static bool isKind(const std::string_view kind); // one of the kinds above

        // ------------ Function ---------- //
        _hot xnote::storage::Record create(const std::string& kind, const std::string& data, const xnote::storage::Author& author, const std::string& id = ""); // id empty: a ULID (journal: the date); NotebookInvalid / NotebookLimit / NotebookUnknownKind, StorageConflict
        _hot xnote::storage::Record update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op = xnote::storage::Op::Update); // op Revert: a restore, the record may be deleted; StorageNotFound, StorageConflict (from storage)
        _hot xnote::storage::Record remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author);
        _hot _nodiscard std::vector<xnote::notebook::Backlink> backlinks(const std::string& id) const; // pages and journal entries that link to the page of this id, sorted by kind then id
        _hot _nodiscard std::vector<xnote::notebook::Backlink> backlinks(const std::string& kind, const std::string& id) const; // every record with an edge to this one (link, mention, template), by kind, journal newest first
        _hot _nodiscard std::vector<std::string> outgoing(const std::string& kind, const std::string& id) const; // ids (or slugs of titles not resolved yet) a record links to
        _hot void reindex(void); // every edge again (after an import or a restore)

        // ------------ Operator ---------- //
        Notebook& operator=(const Notebook& other) = delete;
        Notebook& operator=(Notebook&& other) = delete;

        // ---------- Constructor --------- //
        explicit Notebook(xnote::notebook::IRecords& records);
        Notebook(const Notebook& other) = delete;
        Notebook(Notebook&& other) = delete;

        // ----------- Destructor --------- //
        ~Notebook() = default;
};

} // namespace end
#endif /* NOTEBOOK_H */
