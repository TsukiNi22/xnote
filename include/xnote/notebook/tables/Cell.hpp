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
##  @file Cell.hpp

File Description:
##  Cell values of the tables: reading, checking, writing, text and conversion between column types
\**************************************************************/

#ifndef CELL_H
    #define CELL_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                      // _cold, _hot, _nodiscard
    #include "xnote/notebook/tables/TablesType.hpp" // xnote::notebook::tables::Column, Value
    #include <string_view>                          // std::string_view
    #include <functional>                           // std::function
    #include <optional>                             // std::optional
    #include <cstddef>                              // std::size_t
    #include <string>                               // std::string

struct yyjson_val;

namespace xnote::notebook::tables { // namespace start
//----------------------------------------------------------------//
/* TYPE */

// The text shown for the id of a relation or file value (the id itself when its target is missing)
using Labels = std::function<std::string(const xnote::notebook::tables::Column&, const std::string&)>;
// The id a typed text points at (an id, or the title of a page / row / media): nullopt when nothing matches
using Resolver = std::function<std::optional<std::string>(const xnote::notebook::tables::Column&, const std::string&)>;

//----------------------------------------------------------------//
/* CLASS */

// Static tools on the values of a cell (contract M4-4C section 3). NotebookTableCell when a value is refused.
class Cell {
    public:
        // ---------- Pre-Function -------- //
        /* types */
        _cold _nodiscard static std::string typeName(const xnote::notebook::tables::ColumnType type); // "text", "multiselect", ...
        _cold _nodiscard static std::optional<xnote::notebook::tables::ColumnType> typeOf(const std::string_view name);
        _cold _nodiscard static bool allows(const xnote::notebook::tables::ColumnType type, const std::string_view op); // the filter operators of a type
        _cold _nodiscard static bool allowsSummary(const xnote::notebook::tables::ColumnType type, const std::string_view summary);

        /* text */
        _hot _nodiscard static std::string fold(const std::string_view text); // NFD without the marks (Latin letters), lower case, spaces collapsed
        _hot _nodiscard static std::string quote(const std::string_view text); // "text" as JSON
        _cold _nodiscard static std::string number(const double value); // 5, 2.5: the shortest form
        _cold _nodiscard static bool isDay(const std::string_view text); // YYYY-MM-DD, a real day
        _cold _nodiscard static std::string today(void); // the local day

        /* values */
        _hot _nodiscard static xnote::notebook::tables::Value read(yyjson_val* json, const std::string& column); // any JSON value, as it is; the shape only
        _hot _nodiscard static xnote::notebook::tables::Value check(const xnote::notebook::tables::Column& column, const xnote::notebook::tables::Value& value, const bool title); // normalized for the column: empty values stay empty; title = the title column
        _hot _nodiscard static std::string json(const xnote::notebook::tables::Value& value); // JSON text
        _hot _nodiscard static std::string text(const xnote::notebook::tables::Column& column, const xnote::notebook::tables::Value& value, const std::string& lang, const xnote::notebook::tables::Labels& labels); // the shown text
        _hot _nodiscard static xnote::notebook::tables::Value convert(const xnote::notebook::tables::Column& from, const xnote::notebook::tables::Value& value, const xnote::notebook::tables::Column& to, const std::string& lang, const xnote::notebook::tables::Labels& labels, const xnote::notebook::tables::Resolver& resolver, bool& lost); // lost: data was dropped

        // ------------ Function ---------- //
        _cold _nodiscard static inline bool isChoice(const xnote::notebook::tables::ColumnType type) {return type == ColumnType::Select || type == ColumnType::Multiselect || type == ColumnType::Person;}; // select, multiselect, person: have options
        _cold _nodiscard static inline bool isList(const xnote::notebook::tables::ColumnType type)   {return type == ColumnType::Multiselect || type == ColumnType::Relation || type == ColumnType::File;}; // multiselect, relation, file
        _cold _nodiscard static inline bool canGroup(const xnote::notebook::tables::ColumnType type) {return Cell::isChoice(type) || type == ColumnType::Checkbox || type == ColumnType::Rating;}; // select, multiselect, person, checkbox, rating
        _hot _nodiscard static inline bool isEmpty(const xnote::notebook::tables::Value& value)      {return value.kind == Value::Kind::Empty;};

        // ------------ Operator ---------- //
        Cell& operator=(const Cell& other) = delete;
        Cell& operator=(Cell&& other) = delete;

        // ---------- Constructor --------- //
        Cell() = delete;
        Cell(const Cell& other) = delete;
        Cell(Cell&& other) = delete;

        // ----------- Destructor --------- //
        ~Cell() = default;
};

} // namespace end
#endif /* CELL_H */
