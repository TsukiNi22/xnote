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
##  @file TablesType.hpp

File Description:
##  Types of the tables: columns, values, views, queries and their answers
\**************************************************************/

#ifndef TABLESTYPE_H
    #define TABLESTYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include "xnote/storage/StorageType.hpp" // xnote::storage::Record
    #include <cstdint>                       // std::uint8_t, std::uint64_t
    #include <cstddef>                       // std::size_t
    #include <string>                        // std::string
    #include <vector>                        // std::vector
    #include <utility>                       // std::pair
    #include <optional>                      // std::optional
    #include <map>                           // std::map

namespace xnote::notebook::tables { // namespace start
//----------------------------------------------------------------//
/* ENUM */

enum class ColumnType: std::uint8_t {
    Text,
    Number,
    Select,
    Multiselect,
    Person,
    Date,
    Checkbox,
    Rating,
    Url,
    Relation,
    File,
};

//----------------------------------------------------------------//
/* STRUCT */

// Limits of the tables (contract M4-4C section 2)
struct Limits {
    static constexpr std::size_t table = 1u << 20;     // bytes of a table record
    static constexpr std::size_t row = 256u << 10;     // bytes of a row record
    static constexpr std::size_t rows = 20000;         // live rows of a table
    static constexpr std::size_t columns = 100;
    static constexpr std::size_t views = 50;
    static constexpr std::size_t options = 500;
    static constexpr std::size_t text = 16u << 10;     // bytes of a text cell
    static constexpr std::size_t title = 1024;         // bytes of the title cell
    static constexpr std::size_t list = 100;           // values of a multiselect, relation or file cell
    static constexpr std::size_t filters = 20;
    static constexpr std::size_t sorts = 8;
    static constexpr std::size_t filterValue = 256;
    static constexpr std::size_t words = 16;
    static constexpr std::size_t query = 256;          // bytes of the q parameter
    static constexpr std::size_t url = 2048;
    static constexpr std::size_t choice = 200;         // bytes of an option or of a name
    static constexpr std::size_t id = 64;
};

// A cell value, whatever its column type
struct Value {
    enum class Kind: std::uint8_t {Empty, Bool, Number, Text, List, Lang};

    xnote::notebook::tables::Value::Kind kind = xnote::notebook::tables::Value::Kind::Empty;
    bool flag = false;                          // Bool
    double number = 0.0;                        // Number
    std::string text;                           // Text
    std::vector<std::string> list;              // List
    std::map<std::string, std::string> langs;   // Lang: one text per language
};

struct Column {
    std::string id;
    xnote::notebook::tables::ColumnType type = xnote::notebook::tables::ColumnType::Text;
    std::vector<std::string> options;           // select, multiselect, person
    std::string target = "pages";               // relation: pages or a table id
};

struct Filter {
    std::string col;
    std::string op;
    std::string value;
};

struct Sort {
    std::string col;                            // a column id, @created or @updated
    bool desc = false;
};

struct View {
    std::string id;
    std::string type = "table";                 // table, cards, kanban, calendar
    std::vector<xnote::notebook::tables::Filter> filters;
    std::vector<xnote::notebook::tables::Sort> sorts;
    std::string groupBy;
};

struct Table {
    std::string id;
    std::vector<xnote::notebook::tables::Column> columns; // columns[0] = the title column
    std::vector<xnote::notebook::tables::View> views;
};

// The parameters of GET /b/{b}/tables/{t}/rows
struct RowQuery {
    std::string view;
    std::optional<std::vector<xnote::notebook::tables::Filter>> filters; // set = replaces the ones of the view
    std::optional<std::vector<xnote::notebook::tables::Sort>> sorts;
    std::string q;
    std::string group;
    std::optional<std::string> key;             // with group: one lane only
    std::vector<std::pair<std::string, std::string>> sums; // column, summary
    std::vector<std::string> cols;              // empty = every cell
    std::string lang;
    std::string today;                          // YYYY-MM-DD, empty = the server's day
    std::size_t limit = 100;
    std::size_t offset = 0;                     // the decoded cursor
};

struct RowGroup {
    std::string key;                            // "" = the empty group, "true" / "false", "5".."0"
    std::size_t count = 0;
};

struct RowAnswer {
    std::vector<xnote::storage::Record> rows;   // the page, in order
    std::size_t next = 0;                       // offset of the next page, 0 = last page
    std::size_t total = 0;
    std::size_t tableRows = 0;
    std::uint64_t tableRev = 0;
    bool grouped = false;
    std::vector<xnote::notebook::tables::RowGroup> groups;
    std::vector<std::pair<std::string, std::string>> summaries; // column, JSON value
};

// Result of a bulk column write
struct BulkResult {
    xnote::storage::Record table;               // the table record as written (or read, in a dry run)
    std::size_t rows = 0;                       // rows written
    std::size_t cleared = 0;                    // cells that lost data
    std::size_t converted = 0;                  // cells that change
    std::vector<std::string> samples;           // dry run: JSON {"id", "from", "to"}
};

} // namespace end
#endif /* TABLESTYPE_H */
