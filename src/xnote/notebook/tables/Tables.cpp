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
##  @file Tables.cpp

File Description:
##  Service of the tables of the Notebook: validation, rows, query, column changes, cascades and the split of older bases
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/tables/TableCheck.hpp"
#include "xnote/notebook/tables/RowEngine.hpp"
#include "xnote/notebook/tables/Tables.hpp"
#include "xnote/notebook/tables/Cell.hpp"
#include <unordered_set>
#include <string_view>
#include <functional>
#include <algorithm>
#include <optional>
#include <yyjson.h>
#include <cstdlib>
#include <cstdint>
#include <cstddef>
#include <memory>
#include <random>
#include <chrono>
#include <string>
#include <vector>
#include <map>

namespace {

using xnote::notebook::tables::Cell;
using xnote::notebook::tables::Column;
using xnote::notebook::tables::ColumnType;
using xnote::notebook::tables::Limits;
using xnote::notebook::tables::Row;
using xnote::notebook::tables::Table;
using xnote::notebook::tables::TableCheck;
using xnote::notebook::tables::Value;

constexpr std::size_t PAGE = 1000;
constexpr std::size_t SAMPLES = 5;

// ---------- Errors ---------- //
[[noreturn]] void invalid(const std::string_view rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookInvalid, std::string(rule));
}

[[noreturn]] void columnError(const std::string_view rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookTableColumn, std::string(rule));
}

[[noreturn]] void notFound(void)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound);
}

[[noreturn]] void missingTable(const std::string_view id)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookTableMissing, "the table '" + std::string(id) + "' does not exist");
}

[[noreturn]] void conflict(const std::uint64_t current)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageConflict, "current revision " + std::to_string(current));
}

// ---------- Ids ---------- //
// ULID: 48 bits of time (ms) then 80 random bits, Crockford base 32 (26 characters)
std::string newUlid(void)
{
    static constexpr std::string_view alphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
    std::uint64_t time = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count());
    std::random_device device;
    std::string id(26, '0');

    for (std::size_t i = 10; i > 0; --i) {
        id[i - 1] = alphabet[time & 31];
        time >>= 5;
    }
    for (std::size_t i = 10; i < 26; ++i) id[i] = alphabet[device() & 31];
    return id;
}

// ---------- JSON ---------- //
std::string str(yyjson_val* value)
{
    return std::string(yyjson_get_str(value), yyjson_get_len(value));
}

// A text member of a JSON object text ("" when missing)
std::string textMember(const std::string& json, const char* key)
{
    yyjson_doc* doc = yyjson_read(json.data(), json.size(), YYJSON_READ_NOFLAG);
    std::string out;

    if (doc == nullptr) return out;
    yyjson_val* value = yyjson_obj_get(yyjson_doc_get_root(doc), key);

    if (value != nullptr && yyjson_is_str(value)) out = str(value);
    yyjson_doc_free(doc);
    return out;
}

// An editable copy of a JSON text
class Edit {
    private:
        yyjson_doc* _in = nullptr;

    public:
        yyjson_mut_doc* doc = nullptr;
        yyjson_mut_val* root = nullptr;

        std::string write(void) const
        {
            std::size_t length = 0;
            char* text = yyjson_mut_write(this->doc, YYJSON_WRITE_NOFLAG, &length);
            std::string out;

            if (text == nullptr) invalid("data cannot be written");
            out.assign(text, length);
            std::free(text);
            return out;
        }

        Edit& operator=(const Edit& other) = delete;
        Edit(const Edit& other) = delete;

        explicit Edit(const std::string& json)
        {
            this->_in = yyjson_read(json.data(), json.size(), YYJSON_READ_NOFLAG);
            if (this->_in == nullptr) invalid("stored data is not valid JSON");
            this->doc = yyjson_doc_mut_copy(this->_in, nullptr);
            this->root = this->doc == nullptr ? nullptr : yyjson_mut_doc_get_root(this->doc);
            if (this->root == nullptr || !yyjson_mut_is_obj(this->root)) invalid("stored data is not an object");
        }

        ~Edit()
        {
            yyjson_mut_doc_free(this->doc);
            yyjson_doc_free(this->_in);
        }
};

std::string mstr(yyjson_mut_val* value)
{
    return value != nullptr && yyjson_mut_is_str(value) ? std::string(yyjson_mut_get_str(value), yyjson_mut_get_len(value)) : std::string();
}

yyjson_mut_val* column_(Edit& edit, const std::string& id)
{
    yyjson_mut_val* columns = yyjson_mut_obj_get(edit.root, "columns");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_mut_val* item = nullptr;

    if (columns == nullptr) return nullptr;
    yyjson_mut_arr_foreach(columns, index, count, item)
        if (mstr(yyjson_mut_obj_get(item, "id")) == id) return item;
    return nullptr;
}

// Remove the members of an array for which `drop` is true
void filterArray(yyjson_mut_val* array, const std::function<bool(yyjson_mut_val*)>& drop)
{
    std::vector<std::size_t> gone;
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_mut_val* item = nullptr;

    if (array == nullptr || !yyjson_mut_is_arr(array)) return;
    yyjson_mut_arr_foreach(array, index, count, item)
        if (drop(item)) gone.push_back(index);
    for (std::size_t i = gone.size(); i > 0; i--) (void)yyjson_mut_arr_remove(array, gone[i - 1]);
}

// What the views keep of a column: `type` = its new type (nullopt: the column is gone)
void fixViews(Edit& edit, const std::string& id, const std::optional<ColumnType> type)
{
    yyjson_mut_val* views = yyjson_mut_obj_get(edit.root, "views");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_mut_val* view = nullptr;

    if (views == nullptr) return;
    yyjson_mut_arr_foreach(views, index, count, view) {
        filterArray(yyjson_mut_obj_get(view, "filters"), [&](yyjson_mut_val* item) {
            return mstr(yyjson_mut_obj_get(item, "col")) == id && (!type || !Cell::allows(*type, mstr(yyjson_mut_obj_get(item, "op"))));
        });
        if (!type) {
            filterArray(yyjson_mut_obj_get(view, "sorts"), [&](yyjson_mut_val* item) {return mstr(yyjson_mut_obj_get(item, "col")) == id;});
            filterArray(yyjson_mut_obj_get(view, "order"), [&](yyjson_mut_val* item) {return mstr(item) == id;});
            filterArray(yyjson_mut_obj_get(view, "hidden"), [&](yyjson_mut_val* item) {return mstr(item) == id;});
            (void)yyjson_mut_obj_remove_key(yyjson_mut_obj_get(view, "widths"), id.c_str());
        }
        if (mstr(yyjson_mut_obj_get(view, "groupBy")) == id && (!type || !Cell::canGroup(*type))) (void)yyjson_mut_obj_remove_key(view, "groupBy");
        if (mstr(yyjson_mut_obj_get(view, "dateCol")) == id && (!type || *type != ColumnType::Date)) (void)yyjson_mut_obj_remove_key(view, "dateCol");
        if (mstr(yyjson_mut_obj_get(view, "cover")) == id && (!type || *type != ColumnType::File)) (void)yyjson_mut_obj_remove_key(view, "cover");
        yyjson_mut_val* sum = yyjson_mut_obj_get(view, "sum");

        if (sum != nullptr && yyjson_mut_is_obj(sum)) {
            yyjson_mut_val* kind = yyjson_mut_obj_get(sum, id.c_str());

            if (kind != nullptr && (!type || !Cell::allowsSummary(*type, mstr(kind)))) (void)yyjson_mut_obj_remove_key(sum, id.c_str());
        }
    }
}

// ---------- Rows ---------- //
// The data of a row with one cell set (a JSON text) or removed (empty text)
std::string withCell(const std::string& data, const std::string& id, const std::string& json)
{
    Edit edit(data);
    yyjson_mut_val* cells = yyjson_mut_obj_get(edit.root, "cells");

    if (cells == nullptr || !yyjson_mut_is_obj(cells)) {
        cells = yyjson_mut_obj(edit.doc);
        yyjson_mut_obj_add_val(edit.doc, edit.root, "cells", cells);
    }
    (void)yyjson_mut_obj_remove_key(cells, id.c_str());
    if (!json.empty()) (void)yyjson_mut_obj_add(cells, yyjson_mut_strcpy(edit.doc, id.c_str()), yyjson_mut_rawcpy(edit.doc, json.c_str()));
    return edit.write();
}

xnote::storage::Author author_(const std::string& name)
{
    xnote::storage::Author out;

    out.name = name;
    return out;
}

// ---------- Column changes ---------- //
// A column by its id, nullptr when the table has none
const Column* columnOf(const Table& table, const std::string& id)
{
    const Column* found = nullptr;

    for (const Column& one: table.columns)
        if (one.id == id) found = &one;
    return found;
}

// A cell to write after the type change of its column
struct CellChange {
    xnote::storage::Record record;
    std::string json; // the new cell, "" = removed
};

// The type change of a column: what converting a cell takes, then what the rows give
struct Retype {
    const Column& from;
    const Column& to;
    const std::string& lang;
    xnote::notebook::tables::Labels labels;
    xnote::notebook::tables::Resolver resolver;
    std::vector<CellChange> changes;
    std::vector<std::string> values; // the values met by a choice column, for its options
};

// Convert the cell of the column in every row: counts and samples go to `result`, the cells to write to `work`
void convertRows(const std::vector<xnote::storage::Record>& rows, const Table& table, Retype& work, xnote::notebook::tables::BulkResult& result)
{
    for (const xnote::storage::Record& one: rows) {
        const Row row = TableCheck::readRow(table, one);
        const auto cell = row.cells.find(work.from.id);
        bool lost = false;

        if (cell == row.cells.end()) continue;
        result.rows++;
        const Value after = Cell::convert(work.from, cell->second, work.to, work.lang, work.labels, work.resolver, lost);
        const std::string before = Cell::json(cell->second);
        const std::string now = Cell::isEmpty(after) ? "" : Cell::json(after);

        if (lost) {
            result.cleared++;
            if (result.samples.size() < SAMPLES) result.samples.push_back("{\"id\":" + Cell::quote(one.id) + ",\"from\":" + before + ",\"to\":" + (now.empty() ? "null" : now) + "}");
        }
        if (now == before) continue;
        result.converted++;
        work.changes.push_back({one, now});
        if (Cell::isChoice(work.to.type) && !Cell::isEmpty(after)) {
            if (after.kind == Value::Kind::List) work.values.insert(work.values.end(), after.list.begin(), after.list.end());
            else work.values.push_back(after.text);
        }
    }
}

// The options of the new column: the ones given (a JSON list), else those of the old one and every value met
std::vector<std::string> retypedOptions(const Retype& work, const std::string& optionsJson)
{
    std::vector<std::string> options;

    if (!Cell::isChoice(work.to.type)) return options;
    if (optionsJson.empty()) {
        if (Cell::isChoice(work.from.type)) options = work.from.options;
        for (const std::string& value: work.values)
            if (std::find(options.begin(), options.end(), value) == options.end()) options.push_back(value);
        return options;
    }
    yyjson_doc* doc = yyjson_read(optionsJson.data(), optionsJson.size(), YYJSON_READ_NOFLAG);
    std::size_t at = 0;
    std::size_t total = 0;
    yyjson_val* item = nullptr;

    if (doc == nullptr || !yyjson_is_arr(yyjson_doc_get_root(doc))) {
        yyjson_doc_free(doc);
        columnError("options must be a list of texts");
    }
    yyjson_arr_foreach(yyjson_doc_get_root(doc), at, total, item)
        if (yyjson_is_str(item)) options.push_back(str(item));
    yyjson_doc_free(doc);
    return options;
}

// The table record with the column retyped and its views fixed, checked; `after` = the table it describes
std::string retypedTable(const std::string& data, const Column& next, Table& after)
{
    Edit edit(data);
    yyjson_mut_val* node = column_(edit, next.id);

    if (node == nullptr) notFound();
    (void)yyjson_mut_obj_remove_key(node, "type");
    (void)yyjson_mut_obj_remove_key(node, "options");
    (void)yyjson_mut_obj_remove_key(node, "target");
    yyjson_mut_obj_add_strcpy(edit.doc, node, "type", Cell::typeName(next.type).c_str());
    if (Cell::isChoice(next.type)) {
        yyjson_mut_val* options = yyjson_mut_arr(edit.doc);

        for (const std::string& option: next.options) yyjson_mut_arr_add_strcpy(edit.doc, options, option.c_str());
        yyjson_mut_obj_add_val(edit.doc, node, "options", options);
    }
    if (next.type == ColumnType::Relation) yyjson_mut_obj_add_strcpy(edit.doc, node, "target", next.target.c_str());
    fixViews(edit, next.id, next.type);
    return TableCheck::table(edit.write(), nullptr, after);
}

// ---------- Option rename ---------- //
// Rename an option of a column, merged when the new name is one already
void renameChoice(Edit& edit, const std::string& columnId, const std::string& from, const std::string& to)
{
    yyjson_mut_val* node = column_(edit, columnId);
    yyjson_mut_val* options = yyjson_mut_obj_get(node, "options");
    bool seen = false;

    if (options == nullptr) {
        options = yyjson_mut_arr(edit.doc);
        yyjson_mut_obj_add_val(edit.doc, node, "options", options);
    }
    filterArray(options, [&](yyjson_mut_val* item) {
        if (mstr(item) == to) {
            if (seen) return true;
            seen = true;
        }
        return false;
    });
    std::size_t at = 0;
    std::size_t total = 0;
    yyjson_mut_val* item = nullptr;
    bool had = false;

    yyjson_mut_arr_foreach(options, at, total, item)
        if (mstr(item) == from) had = true;
    if (had && seen) filterArray(options, [&](yyjson_mut_val* option) {return mstr(option) == from;});
    else if (had) {
        std::size_t position = 0;

        yyjson_mut_arr_foreach(options, at, total, item)
            if (mstr(item) == from) position = at;
        (void)yyjson_mut_arr_remove(options, position);
        yyjson_mut_arr_insert(options, yyjson_mut_strcpy(edit.doc, to.c_str()), position);
    }
}

// The filters of the views on this column follow the new name
void renameFilters(Edit& edit, const std::string& columnId, const std::string& from, const std::string& to)
{
    yyjson_mut_val* views = yyjson_mut_obj_get(edit.root, "views");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_mut_val* view = nullptr;
    std::size_t at = 0;
    std::size_t total = 0;
    yyjson_mut_val* item = nullptr;

    if (views == nullptr) return;
    yyjson_mut_arr_foreach(views, index, count, view) {
        yyjson_mut_val* filters = yyjson_mut_obj_get(view, "filters");

        if (filters == nullptr) continue;
        yyjson_mut_arr_foreach(filters, at, total, item)
            if (mstr(yyjson_mut_obj_get(item, "col")) == columnId && mstr(yyjson_mut_obj_get(item, "value")) == from) {
                (void)yyjson_mut_obj_remove_key(item, "value");
                yyjson_mut_obj_add_strcpy(edit.doc, item, "value", to.c_str());
            }
    }
}

// Rename the option inside a cell value, false when the cell does not hold it
bool renameCell(Value& value, const std::string& from, const std::string& to)
{
    if (value.kind == Value::Kind::Text && value.text == from) {
        value.text = to;
        return true;
    }
    if (value.kind != Value::Kind::List || std::find(value.list.begin(), value.list.end(), from) == value.list.end()) return false;
    std::vector<std::string> list;

    for (const std::string& item: value.list) {
        const std::string name = item == from ? to : item;

        if (std::find(list.begin(), list.end(), name) == list.end()) list.push_back(name);
    }
    value.list = list;
    return true;
}

// ---------- Inline rows of older bases ---------- //
// The cells of an inline row as members of a JSON object; a value its column refuses is dropped
std::string inlineCells(yyjson_mut_val* cells, const Table& table)
{
    std::string out;
    std::size_t i = 0;
    std::size_t n = 0;
    yyjson_mut_val* key = nullptr;
    yyjson_mut_val* value = nullptr;

    if (cells == nullptr || !yyjson_mut_is_obj(cells)) return out;
    yyjson_mut_obj_foreach(cells, i, n, key, value) {
        const std::string column = mstr(key);
        const Column* one = nullptr;
        std::size_t size = 0;
        char* text = yyjson_mut_val_write(value, YYJSON_WRITE_NOFLAG, &size);

        for (const Column& candidate: table.columns)
            if (candidate.id == column) one = &candidate;
        if (one != nullptr && text != nullptr) {
            yyjson_doc* part = yyjson_read(text, size, YYJSON_READ_NOFLAG);

            try {
                const Value checked = Cell::check(*one, Cell::read(yyjson_doc_get_root(part), column), one == &table.columns[0]);

                if (!Cell::isEmpty(checked)) out += (out.empty() ? "" : ",") + Cell::quote(column) + ":" + Cell::json(checked);
            } catch (const utils::exception::IException&) { /* a refused value is dropped */ }
            yyjson_doc_free(part);
        }
        std::free(text);
    }
    return out;
}

// The inline rows of a table as the (id, data) of `rows` records, up to the row limit
std::vector<std::pair<std::string, std::string>> inlineRows(yyjson_mut_val* list, const Table& table, const std::string& tableId)
{
    std::vector<std::pair<std::string, std::string>> rows;
    std::size_t at = 0;
    std::size_t total = 0;
    yyjson_mut_val* item = nullptr;

    yyjson_mut_arr_foreach(list, at, total, item) {
        std::string id = mstr(yyjson_mut_obj_get(item, "id"));

        if (rows.size() >= Limits::rows) break;
        if (!TableCheck::isRowPart(id)) id = newUlid();
        rows.emplace_back(id, "{\"table\":" + Cell::quote(tableId) + ",\"cells\":{" + inlineCells(yyjson_mut_obj_get(item, "cells"), table) + "}}");
    }
    return rows;
}

}

// ---------- Pre-Function ---------- //
std::string xnote::notebook::tables::Tables::title(const std::string_view rowJson, const std::string_view tableJson)
{
    xnote::storage::Record record;
    Table table;

    try {
        table = TableCheck::parse(tableJson, "");
        record.data = std::string(rowJson);
        return TableCheck::title(table, TableCheck::readRow(table, record), "");
    } catch (const utils::exception::IException&) {
        return "";
    }
}

// ---------- Private ---------- //
xnote::notebook::tables::Table xnote::notebook::tables::Tables::load_(const std::string& id, xnote::storage::Record* record) const
{
    const std::optional<xnote::storage::Record> found = this->_records.get("tables", id);

    if (!found || found->deleted) notFound();
    if (record != nullptr) *record = *found;
    return TableCheck::parse(found->data, id);
}

std::vector<xnote::storage::Record> xnote::notebook::tables::Tables::rowsOf_(const std::string& table, const bool withDeleted) const
{
    std::vector<xnote::storage::Record> out;
    xnote::storage::Query query;

    query.kind = "rows";
    query.prefix = table + ".";
    query.limit = PAGE;
    query.withDeleted = withDeleted;
    for (;;) {
        xnote::storage::Page page = this->_records.list(query);

        for (xnote::storage::Record& record: page.records) out.push_back(std::move(record));
        if (page.next.empty()) break;
        query.cursor = page.next;
    }
    return out;
}

void xnote::notebook::tables::Tables::indexRow_(const xnote::storage::Record& row, const xnote::notebook::tables::Table& table)
{
    xnote::storage::Ref from;
    std::vector<xnote::storage::Ref> relations;
    std::vector<xnote::storage::Ref> files;
    bool hasRelation = false;
    bool hasFile = false;
    const Row parsed = TableCheck::readRow(table, row);

    from.kind = "rows";
    from.id = row.id;
    for (const Column& column: table.columns) {
        if (column.type != ColumnType::Relation && column.type != ColumnType::File) continue;
        const auto found = parsed.cells.find(column.id);

        (column.type == ColumnType::Relation ? hasRelation : hasFile) = true;
        if (row.deleted || found == parsed.cells.end()) continue;
        for (const std::string& id: found->second.list) {
            xnote::storage::Ref to;

            to.kind = column.type == ColumnType::File ? "media" : (column.target == "pages" ? "pages" : "rows");
            to.id = id;
            (column.type == ColumnType::File ? files : relations).push_back(to);
        }
    }
    if (hasRelation) this->_records.setEdges(from, "relation", relations);
    if (hasFile) this->_records.setEdges(from, "file", files);
}

// ---------- Conversion of a column ---------- //
xnote::notebook::tables::Column xnote::notebook::tables::Tables::retyped_(const Column& from, const std::string& type, const std::string& target) const
{
    const std::optional<ColumnType> wanted = Cell::typeOf(type);
    Column next = from;

    if (!wanted) columnError("'" + type + "' is not a column type");
    next.type = *wanted;
    next.target = *wanted == ColumnType::Relation ? (target.empty() ? "pages" : target) : "pages";
    if (next.type == ColumnType::Relation && next.target != "pages") {
        if (!TableCheck::isTableId(next.target)) columnError("the target of a relation is 'pages' or a table");
        try {
            (void)this->load_(next.target);
        } catch (const utils::exception::IException&) { columnError("the target table '" + next.target + "' does not exist"); }
    }
    return next;
}

xnote::notebook::tables::Labels xnote::notebook::tables::Tables::cellLabels_(void) const
{
    std::shared_ptr<std::map<std::string, Table>> tables = std::make_shared<std::map<std::string, Table>>();

    return [this, tables](const Column& column, const std::string& id) -> std::string {
        if (column.type == ColumnType::File) {
            const std::optional<xnote::storage::Record> media = this->_records.get("media", id);
            const std::string name = media ? textMember(media->data, "title") : "";

            return name.empty() ? id : name;
        }
        if (column.target == "pages") {
            const std::optional<xnote::storage::Record> page = this->_records.get("pages", id);
            const std::string name = page ? textMember(page->data, "title") : "";

            return name.empty() ? id : name;
        }
        const std::optional<xnote::storage::Record> row = this->_records.get("rows", id);

        if (!row) return id;
        if (tables->find(column.target) == tables->end()) {
            try {
                (*tables)[column.target] = this->load_(column.target);
            } catch (const utils::exception::IException&) { (*tables)[column.target] = Table(); }
        }
        const Table& other = (*tables)[column.target];
        const std::string name = TableCheck::title(other, TableCheck::readRow(other, *row), "");

        return name.empty() ? id : name;
    };
}

std::map<std::string, std::string> xnote::notebook::tables::Tables::titleIndex_(const std::string& kind, const std::string& target) const
{
    std::map<std::string, std::string> map;
    xnote::storage::Query query;

    query.kind = kind;
    query.limit = PAGE;
    if (kind == "rows") query.prefix = target + ".";
    for (;;) {
        const xnote::storage::Page page = this->_records.list(query);

        for (const xnote::storage::Record& one: page.records) {
            std::string name = textMember(one.data, "title");

            if (kind == "media" && name.empty()) name = textMember(one.data, "name");
            if (kind == "rows") {
                try {
                    const Table other = this->load_(target);

                    name = TableCheck::title(other, TableCheck::readRow(other, one), "");
                } catch (const utils::exception::IException&) { name.clear(); }
            }
            if (!name.empty()) map.emplace(Cell::fold(name), one.id);
        }
        if (page.next.empty()) break;
        query.cursor = page.next;
    }
    return map;
}

xnote::notebook::tables::Resolver xnote::notebook::tables::Tables::cellResolver_(void) const
{
    std::shared_ptr<std::map<std::string, std::map<std::string, std::string>>> index = std::make_shared<std::map<std::string, std::map<std::string, std::string>>>(); // folded title -> id, per target

    return [this, index](const Column& column, const std::string& text) -> std::optional<std::string> {
        const std::string kind = column.type == ColumnType::File ? "media" : (column.target == "pages" ? "pages" : "rows");
        const std::string key = kind + ":" + column.target;
        const std::optional<xnote::storage::Record> direct = TableCheck::isTableId(text) || text.find('.') != std::string::npos ? this->_records.get(kind, text) : std::nullopt;

        if (direct && !direct->deleted && (kind != "rows" || text.rfind(column.target + ".", 0) == 0)) return text;
        if (index->find(key) == index->end()) (*index)[key] = this->titleIndex_(kind, column.target);
        const auto hit = (*index)[key].find(Cell::fold(text));

        return hit == (*index)[key].end() ? std::nullopt : std::optional<std::string>(hit->second);
    };
}

// ---------- Writes ---------- //
xnote::storage::Record xnote::notebook::tables::Tables::create(const std::string& kind, const std::string& data, const xnote::storage::Author& author, const std::string& id)
{
    if (kind == "tables") {
        Table table;

        if (!id.empty() && !TableCheck::isTableId(id)) invalid("id: a table id is 1 to 64 letters, digits, '_' or '-'");
        const std::string json = TableCheck::table(data, nullptr, table);

        return this->_records.create("tables", json, author, id);
    }
    if (kind != "rows") throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookUnknownKind, kind);
    const std::string owner = textMember(data, "table");
    Table table;
    xnote::storage::Record created;
    std::string rowId = id;

    if (owner.empty()) invalid("table: is required, the id of the table of the row");
    try {
        table = this->load_(owner);
    } catch (const utils::exception::IException& e) {
        if (e.getCode() != static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::StorageNotFound)) throw;
        missingTable(owner);
    }
    if (rowId.empty()) rowId = owner + "." + newUlid();
    else if (rowId.rfind(owner + ".", 0) != 0 || !TableCheck::isRowPart(rowId.substr(owner.size() + 1))) invalid("id: a row id is '" + owner + ".' then 1 to 63 letters, digits, '_' or '-'");
    const std::string json = TableCheck::row(table, data);
    xnote::storage::Query query;

    query.kind = "rows";
    query.prefix = owner + ".";
    query.withDeleted = true; // a cheap count first (the deleted rows too), the exact one only when it is near the limit
    if (this->_records.count(query) >= Limits::rows) {
        query.withDeleted = false;
        if (this->_records.count(query) >= Limits::rows) throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookLimit, "a table holds " + std::to_string(Limits::rows) + " rows at most");
    }
    created = this->_records.create("rows", json, author, rowId);
    this->indexRow_(created, table);
    return created;
}

xnote::storage::Record xnote::notebook::tables::Tables::update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op)
{
    const std::optional<xnote::storage::Record> current = this->_records.get(kind, id);
    xnote::storage::Record out;

    if (kind != "tables" && kind != "rows") throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookUnknownKind, kind);
    if (!current || (current->deleted && op != xnote::storage::Op::Revert)) notFound();
    if (kind == "tables") {
        Table next;
        const Table old = TableCheck::parse(current->data, id);
        const std::string json = TableCheck::table(data, &old, next);
        const bool restore = current->deleted;

        this->_records.batch([&]() {
            out = this->_records.update("tables", id, json, rev, author, op);
            if (!restore) return;
            for (const xnote::storage::Record& row: this->rowsOf_(id, true)) { // the rows deleted with the table
                if (!row.deleted || row.updated < current->updated) continue;
                const xnote::storage::Record back = this->_records.update("rows", row.id, row.data, row.rev, author, xnote::storage::Op::Revert);

                this->indexRow_(back, next);
            }
        }, "rows");
        return out;
    }
    const std::string owner = TableCheck::tableOf(id);
    Table table;

    try {
        table = this->load_(owner);
    } catch (const utils::exception::IException& e) {
        if (e.getCode() != static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::StorageNotFound)) throw;
        missingTable(owner);
    }
    const std::string json = TableCheck::row(table, data);

    out = this->_records.update("rows", id, json, rev, author, op);
    this->indexRow_(out, table);
    return out;
}

xnote::storage::Record xnote::notebook::tables::Tables::remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author)
{
    xnote::storage::Record out;

    if (kind == "rows") {
        out = this->_records.remove("rows", id, rev, author);
        for (const char* edge: {"relation", "file"}) {
            xnote::storage::Ref from;

            from.kind = "rows";
            from.id = id;
            this->_records.setEdges(from, edge, {});
        }
        return out;
    }
    if (kind != "tables") throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookUnknownKind, kind);
    const Table table = this->load_(id);

    this->_records.batch([&]() {
        out = this->_records.remove("tables", id, rev, author); // first: the rows then carry a later time than the table
        for (const xnote::storage::Record& row: this->rowsOf_(id, false)) {
            const xnote::storage::Record gone = this->_records.remove("rows", row.id, row.rev, author);

            this->indexRow_(gone, table);
        }
    }, "rows");
    return out;
}

// ---------- Query ---------- //
xnote::notebook::tables::RowAnswer xnote::notebook::tables::Tables::query(const std::string& tableId, const xnote::notebook::tables::RowQuery& request) const
{
    xnote::storage::Record record;
    const Table table = this->load_(tableId, &record);
    std::vector<Row> rows;
    std::shared_ptr<std::map<std::string, std::string>> cache = std::make_shared<std::map<std::string, std::string>>();
    std::shared_ptr<std::map<std::string, Table>> tables = std::make_shared<std::map<std::string, Table>>();

    for (const xnote::storage::Record& one: this->rowsOf_(tableId, false)) rows.push_back(TableCheck::readRow(table, one));
    const xnote::notebook::tables::Labels labels = [this, cache, tables](const Column& column, const std::string& id) -> std::string {
        const std::string key = Cell::typeName(column.type) + ":" + column.target + ":" + id;
        const std::map<std::string, std::string>::iterator hit = cache->find(key);

        if (hit != cache->end()) return hit->second;
        std::string label = id;

        if (column.type == ColumnType::File) {
            const std::optional<xnote::storage::Record> media = this->_records.get("media", id);

            if (media && !media->deleted) {
                label = textMember(media->data, "title");
                if (label.empty()) label = textMember(media->data, "name");
                if (label.empty()) label = id;
            }
        } else if (column.target == "pages") {
            const std::optional<xnote::storage::Record> page = this->_records.get("pages", id);

            if (page && !page->deleted && !textMember(page->data, "title").empty()) label = textMember(page->data, "title");
        } else {
            const std::optional<xnote::storage::Record> row = this->_records.get("rows", id);

            if (row && !row->deleted) {
                if (tables->find(column.target) == tables->end()) {
                    try {
                        (*tables)[column.target] = this->load_(column.target);
                    } catch (const utils::exception::IException&) { (*tables)[column.target] = Table(); }
                }
                const Table& target = (*tables)[column.target];
                const std::string text = TableCheck::title(target, TableCheck::readRow(target, *row), "");

                if (!text.empty()) label = text;
            }
        }
        (*cache)[key] = label;
        return label;
    };
    return xnote::notebook::tables::RowEngine::run(table, rows, request, labels, record.rev);
}

// ---------- Bulk writes ---------- //
xnote::notebook::tables::BulkResult xnote::notebook::tables::Tables::retype(const std::string& tableId, const std::string& columnId, const std::string& type, const std::string& target, const std::string& optionsJson, const bool dryRun, const std::string& lang, const std::uint64_t rev, const xnote::storage::Author& author)
{
    xnote::storage::Record record;
    const Table table = this->load_(tableId, &record);
    xnote::notebook::tables::BulkResult result;
    const Column* found = columnOf(table, columnId);

    if (found == nullptr) notFound();
    if (found == &table.columns[0]) columnError("'" + columnId + "' is the title column: its type cannot change");
    Column next = this->retyped_(*found, type, target);

    result.table = record;
    if (record.rev != rev && !dryRun) conflict(record.rev);
    if (next.type == found->type && next.target == found->target && optionsJson.empty()) return result;

    // convert every cell
    Retype work{*found, next, lang, this->cellLabels_(), this->cellResolver_(), {}, {}};

    convertRows(this->rowsOf_(tableId, false), table, work, result);
    if (dryRun) return result;
    // the new column
    next.options = retypedOptions(work, optionsJson);
    Table after;
    const std::string json = retypedTable(record.data, next, after);
    const bool edges = found->type == ColumnType::Relation || found->type == ColumnType::File || next.type == ColumnType::Relation || next.type == ColumnType::File;

    this->_records.batch([&]() {
        result.table = this->_records.update("tables", tableId, json, rev, author, xnote::storage::Op::Update);
        for (const CellChange& change: work.changes) {
            const xnote::storage::Record written = this->_records.update("rows", change.record.id, withCell(change.record.data, columnId, change.json), change.record.rev, author, xnote::storage::Op::Update);

            if (edges) this->indexRow_(written, after);
        }
    }, "rows");
    return result;
}

xnote::notebook::tables::BulkResult xnote::notebook::tables::Tables::removeColumn(const std::string& tableId, const std::string& columnId, const std::uint64_t rev, const xnote::storage::Author& author)
{
    xnote::storage::Record record;
    const Table table = this->load_(tableId, &record);
    xnote::notebook::tables::BulkResult result;
    const Column* found = columnOf(table, columnId);

    if (found == nullptr) notFound();
    if (found == &table.columns[0]) columnError("'" + columnId + "' is the title column: it cannot be removed");
    if (record.rev != rev) conflict(record.rev);
    Edit edit(record.data);
    yyjson_mut_val* columns = yyjson_mut_obj_get(edit.root, "columns");

    filterArray(columns, [&](yyjson_mut_val* item) {return mstr(yyjson_mut_obj_get(item, "id")) == columnId;});
    fixViews(edit, columnId, std::nullopt);
    Table after;
    const std::string json = TableCheck::table(edit.write(), nullptr, after);
    const bool edges = found->type == ColumnType::Relation || found->type == ColumnType::File;

    this->_records.batch([&]() {
        result.table = this->_records.update("tables", tableId, json, rev, author, xnote::storage::Op::Update);
        for (const xnote::storage::Record& one: this->rowsOf_(tableId, false)) {
            const Row row = TableCheck::readRow(table, one);
            const auto cell = row.cells.find(columnId);

            if (cell == row.cells.end()) continue;
            result.rows++;
            result.cleared++;
            const xnote::storage::Record written = this->_records.update("rows", one.id, withCell(one.data, columnId, ""), one.rev, author, xnote::storage::Op::Update);

            if (edges) {
                xnote::storage::Ref from;

                from.kind = "rows";
                from.id = one.id;
                this->_records.setEdges(from, found->type == ColumnType::File ? "file" : "relation", {});
                this->indexRow_(written, after);
            }
        }
    }, "rows");
    result.converted = result.rows;
    return result;
}

xnote::notebook::tables::BulkResult xnote::notebook::tables::Tables::renameOption(const std::string& tableId, const std::string& columnId, const std::string& from, const std::string& to, const std::uint64_t rev, const xnote::storage::Author& author)
{
    xnote::storage::Record record;
    const Table table = this->load_(tableId, &record);
    xnote::notebook::tables::BulkResult result;
    const Column* found = columnOf(table, columnId);

    if (found == nullptr) notFound();
    if (!Cell::isChoice(found->type)) columnError("'" + columnId + "' has no options");
    if (record.rev != rev) conflict(record.rev);
    if (to.empty() || to.size() > Limits::choice || from.empty()) columnError("an option is a text of 1 to " + std::to_string(Limits::choice) + " bytes");
    Edit edit(record.data);

    renameChoice(edit, columnId, from, to);
    renameFilters(edit, columnId, from, to);
    Table after;
    const std::string json = TableCheck::table(edit.write(), nullptr, after);

    this->_records.batch([&]() {
        result.table = this->_records.update("tables", tableId, json, rev, author, xnote::storage::Op::Update);
        for (const xnote::storage::Record& one: this->rowsOf_(tableId, false)) {
            const Row row = TableCheck::readRow(table, one);
            const auto cell = row.cells.find(columnId);

            if (cell == row.cells.end()) continue;
            Value now = cell->second;

            if (!renameCell(now, from, to)) continue;
            (void)this->_records.update("rows", one.id, withCell(one.data, columnId, Cell::json(now)), one.rev, author, xnote::storage::Op::Update);
            result.rows++;
        }
    }, "rows");
    result.converted = result.rows;
    return result;
}

// ---------- Older bases ---------- //
std::size_t xnote::notebook::tables::Tables::split(void)
{
    std::size_t moved = 0;
    xnote::storage::Query query;

    query.kind = "tables";
    query.limit = PAGE;
    for (;;) {
        const xnote::storage::Page page = this->_records.list(query);

        for (const xnote::storage::Record& record: page.records) {
            Edit edit(record.data);
            yyjson_mut_val* inline_ = yyjson_mut_obj_get(edit.root, "rows");

            if (inline_ == nullptr || !yyjson_mut_is_arr(inline_)) continue;
            const Table table = TableCheck::parse(record.data, record.id);

            if (table.columns.empty()) continue;
            const std::vector<std::pair<std::string, std::string>> rows = inlineRows(inline_, table, record.id); // id, data

            (void)yyjson_mut_obj_remove_key(edit.root, "rows");
            std::string json = edit.write();
            Table checked;

            try {
                json = TableCheck::table(json, nullptr, checked);
            } catch (const utils::exception::IException&) { /* an old table the rules refuse: stored as it is, without its rows */ }
            this->_records.batch([&]() {
                for (const std::pair<std::string, std::string>& row: rows) {
                    try {
                        const xnote::storage::Record created = this->_records.create("rows", row.second, author_("xnote"), record.id + "." + row.first);

                        this->indexRow_(created, table);
                        moved++;
                    } catch (const utils::exception::IException& e) {
                        if (e.getCode() != static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::StorageConflict)) throw;
                    }
                }
                (void)this->_records.update("tables", record.id, json, record.rev, author_("xnote"), xnote::storage::Op::Update);
            }, "rows");
        }
        if (page.next.empty()) break;
        query.cursor = page.next;
    }
    return moved;
}

// ---------- Constructor ---------- //
xnote::notebook::tables::Tables::Tables(xnote::notebook::IRecords& records): _records{records}
{
    /* Nothing */
}
