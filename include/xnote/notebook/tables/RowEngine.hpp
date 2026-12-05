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
##  @file RowEngine.hpp

File Description:
##  Query of the rows of a table: filters, search words, stable sorts, groups, summaries and paging on typed values
\**************************************************************/

#ifndef ROWENGINE_H
    #define ROWENGINE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                      // _cold, _hot, _nodiscard
    #include "xnote/notebook/tables/TableCheck.hpp" // xnote::notebook::tables::Row
    #include "xnote/notebook/tables/Cell.hpp"       // xnote::notebook::tables::Labels
    #include "xnote/notebook/tables/TablesType.hpp" // xnote::notebook::tables::Table, RowQuery, RowAnswer
    #include <string_view>                          // std::string_view
    #include <cstdint>                              // std::uint64_t
    #include <vector>                               // std::vector

namespace xnote::notebook::tables { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// The rules of contract M4-4C section 5 on rows already read. NotebookTableQuery / NotebookTableColumn for a query it refuses.
class RowEngine {
    public:
        // ---------- Pre-Function -------- //
        /* parameters (the texts of the query string) */
        _cold _nodiscard static xnote::notebook::tables::Filter parseFilter(const std::string_view spec); // <col>:<op>:<value>
        _cold _nodiscard static xnote::notebook::tables::Sort parseSort(const std::string_view spec); // <col>:<asc|desc>
        _cold _nodiscard static std::pair<std::string, std::string> parseSum(const std::string_view spec); // <col>:<summary>
        _cold _nodiscard static std::string addDays(const std::string_view day, const long days); // YYYY-MM-DD + days

        // ------------ Function ---------- //
        _hot _nodiscard static xnote::notebook::tables::RowAnswer run(const xnote::notebook::tables::Table& table, const std::vector<xnote::notebook::tables::Row>& rows, const xnote::notebook::tables::RowQuery& query, const xnote::notebook::tables::Labels& labels, const std::uint64_t tableRev); // rows in creation order

        // ------------ Operator ---------- //
        RowEngine& operator=(const RowEngine& other) = delete;
        RowEngine& operator=(RowEngine&& other) = delete;

        // ---------- Constructor --------- //
        RowEngine() = delete;
        RowEngine(const RowEngine& other) = delete;
        RowEngine(RowEngine&& other) = delete;

        // ----------- Destructor --------- //
        ~RowEngine() = default;
};

} // namespace end
#endif /* ROWENGINE_H */
