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
##  @file Tables.hpp

File Description:
##  Service of the tables of the Notebook: validation, rows, query, column changes, cascades and the split of older bases
\**************************************************************/

#ifndef TABLES_H
    #define TABLES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                          // _cold, _hot, _nodiscard
    #include "xnote/notebook/tables/TablesType.hpp"     // xnote::notebook::tables::RowQuery, RowAnswer, BulkResult
    #include "xnote/notebook/tables/Cell.hpp"           // xnote::notebook::tables::Labels, Resolver
    #include "xnote/storage/StorageType.hpp"            // xnote::storage::Record, Author, Op
    #include "xnote/notebook/IRecords.hpp"              // xnote::notebook::IRecords
    #include <string_view>                              // std::string_view
    #include <cstdint>                                  // std::uint64_t
    #include <cstddef>                                  // std::size_t
    #include <string>                                   // std::string
    #include <map>                                      // std::map

namespace xnote::notebook::tables { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Service of the kinds `tables` and `rows` (contract docs/dev/api/M4-4C.md), on the records of an open base.
// Notebook sends every write of these two kinds here: create / update / remove / restore. Not thread safe: the caller
// serializes the writes (the base worker). Errors: NotebookInvalid, NotebookLimit, NotebookTableCell, NotebookTableColumn,
// NotebookTableQuery, NotebookTableMissing, and StorageConflict / StorageNotFound from the records.
class Tables {
    private:
        xnote::notebook::IRecords& _records;

        // ---------- Pre-Function -------- //
        _hot _nodiscard xnote::notebook::tables::Table load_(const std::string& id, xnote::storage::Record* record = nullptr) const; // a live table; StorageNotFound
        _hot void indexRow_(const xnote::storage::Record& row, const xnote::notebook::tables::Table& table); // the relation and file edges of a row
        _hot _nodiscard std::vector<xnote::storage::Record> rowsOf_(const std::string& table, const bool withDeleted) const; // every row of a table, creation order

        /* type change of a column */
        _hot _nodiscard xnote::notebook::tables::Column retyped_(const xnote::notebook::tables::Column& from, const std::string& type, const std::string& target) const; // the column with its new type; NotebookTableColumn
        _hot _nodiscard xnote::notebook::tables::Labels cellLabels_(void) const; // the labels a converted cell takes
        _hot _nodiscard xnote::notebook::tables::Resolver cellResolver_(void) const; // the record a converted text points at
        _hot _nodiscard std::map<std::string, std::string> titleIndex_(const std::string& kind, const std::string& target) const; // folded title -> id of a kind of record

    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static std::string title(const std::string_view rowJson, const std::string_view tableJson); // the title cell of a row as text

        /* writes: the kinds `tables` and `rows` */
        _hot xnote::storage::Record create(const std::string& kind, const std::string& data, const xnote::storage::Author& author, const std::string& id = ""); // id empty: a ULID (rows: <table>.<ULID>)
        _hot xnote::storage::Record update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op = xnote::storage::Op::Update); // op Revert on a table: a restore also brings back the rows deleted with it
        _hot xnote::storage::Record remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author); // a table: its live rows go too

        /* read */
        _hot _nodiscard xnote::notebook::tables::RowAnswer query(const std::string& table, const xnote::notebook::tables::RowQuery& query) const; // NotebookTableQuery / NotebookTableColumn, StorageNotFound

        /* bulk writes of a column (all or nothing) */
        _hot xnote::notebook::tables::BulkResult retype(const std::string& table, const std::string& column, const std::string& type, const std::string& target, const std::string& optionsJson, const bool dryRun, const std::string& lang, const std::uint64_t rev, const xnote::storage::Author& author); // optionsJson empty = derived from the values
        _hot xnote::notebook::tables::BulkResult removeColumn(const std::string& table, const std::string& column, const std::uint64_t rev, const xnote::storage::Author& author);
        _hot xnote::notebook::tables::BulkResult renameOption(const std::string& table, const std::string& column, const std::string& from, const std::string& to, const std::uint64_t rev, const xnote::storage::Author& author);

        /* older bases */
        _cold std::size_t split(void); // tables with inline `rows` (M1 to M3): each row becomes a `rows` record; idempotent; the number of rows moved

        // ------------ Function ---------- //
        /* writes: the kinds `tables` and `rows` */
        _cold _nodiscard static inline bool isKind(const std::string_view kind) {return kind == "tables" || kind == "rows";}; // `tables` or `rows`

        // ------------ Operator ---------- //
        Tables& operator=(const Tables& other) = delete;
        Tables& operator=(Tables&& other) = delete;

        // ---------- Constructor --------- //
        explicit Tables(xnote::notebook::IRecords& records);
        Tables(const Tables& other) = delete;
        Tables(Tables&& other) = delete;

        // ----------- Destructor --------- //
        ~Tables() = default;
};

} // namespace end
#endif /* TABLES_H */
