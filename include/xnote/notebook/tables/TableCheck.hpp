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
##  @file TableCheck.hpp

File Description:
##  Validation of the table and row records: columns, views, cells against their column type
\**************************************************************/

#ifndef TABLECHECK_H
    #define TABLECHECK_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                      // _cold, _hot, _nodiscard
    #include "xnote/notebook/tables/TablesType.hpp" // xnote::notebook::tables::Table, Column
    #include <string_view>                          // std::string_view
    #include <map>                                  // std::map
    #include <string>                               // std::string

namespace xnote::notebook::tables { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// A row as the query engine reads it
struct Row {
    xnote::storage::Record record;
    std::map<std::string, xnote::notebook::tables::Value> cells;
};

//----------------------------------------------------------------//
/* CLASS */

// Every function takes the JSON text sent by the client and gives the normalized JSON text to store.
// A member it does not know stays as it is; one it knows is checked, trimmed and cleaned.
// NotebookInvalid, NotebookLimit, NotebookTableCell, NotebookTableColumn when the data is refused.
class TableCheck {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static xnote::notebook::tables::Table parse(const std::string_view json, const std::string& id); // a stored table, read without the rules of a write
        _hot _nodiscard static std::string table(const std::string_view json, const xnote::notebook::tables::Table* old, xnote::notebook::tables::Table& out); // a table write; old = the stored one: its columns can neither go nor change type
        _hot _nodiscard static std::string row(const xnote::notebook::tables::Table& table, const std::string_view json); // a row write: `table` must be the id of the table, every cell checked against its column
        _hot _nodiscard static xnote::notebook::tables::Row readRow(const xnote::notebook::tables::Table& table, const xnote::storage::Record& record); // the cells of a stored row (a cell of a removed column is ignored)
        _cold _nodiscard static bool isTableId(const std::string_view id); // [A-Za-z0-9_-]{1,64}
        _cold _nodiscard static bool isRowPart(const std::string_view id); // [A-Za-z0-9_-]{1,63}
        _cold _nodiscard static std::string tableOf(const std::string_view rowId); // the text before the first dot, "" when none
        _cold _nodiscard static std::string title(const xnote::notebook::tables::Table& table, const xnote::notebook::tables::Row& row, const std::string& lang); // the title cell as text

        // ------------ Operator ---------- //
        TableCheck& operator=(const TableCheck& other) = delete;
        TableCheck& operator=(TableCheck&& other) = delete;

        // ---------- Constructor --------- //
        TableCheck() = delete;
        TableCheck(const TableCheck& other) = delete;
        TableCheck(TableCheck&& other) = delete;

        // ----------- Destructor --------- //
        ~TableCheck() = default;
};

} // namespace end
#endif /* TABLECHECK_H */
