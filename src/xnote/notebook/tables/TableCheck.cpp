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
##  @file TableCheck.cpp

File Description:
##  Validation of the table and row records: columns, views, cells against their column type
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/tables/TableCheck.hpp"
#include "xnote/notebook/content/Check.hpp"
#include "xnote/notebook/tables/Cell.hpp"
#include <unordered_set>
#include <string_view>
#include <algorithm>
#include <yyjson.h>
#include <cstdlib>
#include <cstddef>
#include <string>
#include <vector>

namespace {

using xnote::notebook::tables::Cell;
using xnote::notebook::tables::Column;
using xnote::notebook::tables::ColumnType;
using xnote::notebook::tables::Limits;
using xnote::notebook::tables::Table;
using xnote::notebook::tables::Value;
using xnote::notebook::tables::View;

constexpr std::size_t DESC_MAX = 2048;
constexpr std::size_t DEPTH_MAX = 32;

// ---------- Errors ---------- //
[[noreturn]] void invalid(const std::string_view path, const std::string_view rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookInvalid, std::string(path) + ": " + std::string(rule));
}

[[noreturn]] void over(const std::string_view path, const std::string_view rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookLimit, std::string(path) + ": " + std::string(rule));
}

[[noreturn]] void column(const std::string_view path, const std::string_view rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookTableColumn, std::string(path) + ": " + std::string(rule));
}

// ---------- JSON ---------- //
// The document of a write: size and depth counted on the text before any parser sees it
class Doc {
    private:
        yyjson_doc* _doc = nullptr;

    public:
        yyjson_val* root = nullptr;

        Doc& operator=(const Doc& other) = delete;
        Doc(const Doc& other) = delete;

        Doc(const std::string_view json, const std::size_t max)
        {
            std::size_t depth = 0;
            bool text = false;

            if (json.size() > max) over("data", "over " + std::to_string(max) + " bytes");
            for (std::size_t i = 0; i < json.size(); i++) {
                const char c = json[i];

                if (text) {
                    if (c == '\\') i++;
                    else if (c == '"') text = false;
                } else if (c == '"') text = true;
                else if (c == '{' || c == '[') {
                    if (++depth > DEPTH_MAX) over("data", "nested over " + std::to_string(DEPTH_MAX) + " levels");
                } else if ((c == '}' || c == ']') && depth > 0) depth--;
            }
            this->_doc = yyjson_read(json.data(), json.size(), YYJSON_READ_NOFLAG);
            if (this->_doc == nullptr) invalid("data", "not valid JSON");
            this->root = yyjson_doc_get_root(this->_doc);
            if (!yyjson_is_obj(this->root)) {
                yyjson_doc_free(this->_doc);
                invalid("data", "must be a JSON object");
            }
        }

        ~Doc()
        {
            yyjson_doc_free(this->_doc);
        }
};

std::string str(yyjson_val* value)
{
    return std::string(yyjson_get_str(value), yyjson_get_len(value));
}

std::string raw(yyjson_val* value)
{
    std::size_t length = 0;
    char* text = yyjson_val_write(value, YYJSON_WRITE_NOFLAG, &length);
    std::string out;

    if (text == nullptr) invalid("data", "cannot be written");
    out.assign(text, length);
    std::free(text);
    return out;
}

bool oneLine(const std::string_view text)
{
    return std::none_of(text.begin(), text.end(), [](const char c) {return static_cast<unsigned char>(c) < 0x20 || c == 0x7f;});
}

bool blank(const std::string_view text)
{
    return std::all_of(text.begin(), text.end(), [](const char c) {return c == ' ' || c == '\t' || c == '\n' || c == '\r';});
}

bool isName(const std::string_view id, const std::size_t max)
{
    return !id.empty() && id.size() <= max && std::all_of(id.begin(), id.end(), [](const char c) {return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-';});
}

// A text or a text by language (names, descriptions): checked, kept as it is
void textOrLang(yyjson_val* value, const std::string& path, const std::size_t max, const bool required)
{
    if (yyjson_is_str(value)) {
        const std::string text = str(value);

        if (required && blank(text)) invalid(path, "must not be empty");
        if (!oneLine(text) && max <= Limits::choice) invalid(path, "must be one line");
        if (text.size() > max) over(path, "over " + std::to_string(max) + " bytes");
        return;
    }
    if (!yyjson_is_obj(value)) invalid(path, "must be a text or a text by language");
    std::size_t index = 0;
    std::size_t count = 0;
    std::size_t members = 0;
    yyjson_val* key = nullptr;
    yyjson_val* item = nullptr;

    yyjson_obj_foreach(value, index, count, key, item) {
        members++;
        if (!xnote::notebook::Check::isLang(str(key))) invalid(path, "language codes are 2 or 3 lower case letters");
        if (!yyjson_is_str(item)) invalid(path, "a text by language holds texts only");
        if (str(item).size() > max) over(path, "over " + std::to_string(max) + " bytes");
        if (max <= Limits::choice && !oneLine(str(item))) invalid(path, "must be one line");
    }
    if (members > xnote::notebook::Limits::languages) over(path, "over " + std::to_string(xnote::notebook::Limits::languages) + " languages");
    if (required && members == 0) invalid(path, "must not be empty");
}

yyjson_val* member(yyjson_val* object, const char* key)
{
    yyjson_val* value = yyjson_obj_get(object, key);

    return value == nullptr || yyjson_is_null(value) ? nullptr : value;
}

const Column* find(const Table& table, const std::string_view id)
{
    for (const Column& one: table.columns)
        if (one.id == id) return &one;
    return nullptr;
}

// ---------- Columns ---------- //
Column readColumn(yyjson_val* json, const std::string& path, const bool strict)
{
    Column out;
    yyjson_val* id = member(json, "id");
    yyjson_val* type = member(json, "type");
    yyjson_val* options = member(json, "options");
    yyjson_val* target = member(json, "target");

    if (!yyjson_is_obj(json)) invalid(path, "must be an object");
    if (id == nullptr || !yyjson_is_str(id) || !isName(str(id), Limits::id)) invalid(path + ".id", "must be 1 to 64 letters, digits, '_' or '-'");
    out.id = str(id);
    if (type == nullptr || !yyjson_is_str(type) || !Cell::typeOf(str(type))) invalid(path + ".type", "must be a column type");
    out.type = *Cell::typeOf(str(type));
    if (options != nullptr) {
        std::size_t index = 0;
        std::size_t count = 0;
        yyjson_val* item = nullptr;

        if (!yyjson_is_arr(options)) invalid(path + ".options", "must be a list of texts");
        if (!Cell::isChoice(out.type) && strict) invalid(path + ".options", "only select, multiselect and person columns have options");
        if (yyjson_arr_size(options) > Limits::options) over(path + ".options", "over " + std::to_string(Limits::options) + " options");
        yyjson_arr_foreach(options, index, count, item) {
            if (!yyjson_is_str(item)) invalid(path + ".options", "must be a list of texts");
            std::string text = str(item);
            std::size_t begin = 0;
            std::size_t end = text.size();

            while (begin < end && (text[begin] == ' ' || text[begin] == '\t')) begin++;
            while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t')) end--;
            text = text.substr(begin, end - begin);
            if (strict && (text.empty() || !oneLine(text))) invalid(path + ".options", "an option is a text of one line");
            if (strict && text.size() > Limits::choice) over(path + ".options", "an option is over " + std::to_string(Limits::choice) + " bytes");
            if (!text.empty() && std::find(out.options.begin(), out.options.end(), text) == out.options.end()) out.options.push_back(text);
        }
    }
    if (target != nullptr) {
        if (!yyjson_is_str(target)) invalid(path + ".target", "must be 'pages' or the id of a table");
        if (strict && out.type != ColumnType::Relation) invalid(path + ".target", "only a relation has a target");
        if (strict && str(target) != "pages" && !isName(str(target), Limits::id)) invalid(path + ".target", "must be 'pages' or the id of a table");
        out.target = str(target);
    }
    return out;
}

// ---------- Views ---------- //
const std::vector<std::string_view> VIEW_TYPES = {"table", "cards", "kanban", "calendar"};

void checkColumn(const Table& table, const std::string& id, const std::string& path, const bool times)
{
    if (times && (id == "@created" || id == "@updated")) return;
    if (find(table, id) == nullptr) column(path, "'" + id + "' is not a column of this table");
}

void readFilters(yyjson_val* json, const Table& table, const std::string& path, View& view)
{
    yyjson_val* filters = member(json, "filters");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* item = nullptr;

    if (filters == nullptr) return;
    if (!yyjson_is_arr(filters)) invalid(path + ".filters", "must be a list");
    if (yyjson_arr_size(filters) > Limits::filters) over(path + ".filters", "over " + std::to_string(Limits::filters) + " filters");
    yyjson_arr_foreach(filters, index, count, item) {
        const std::string at = path + ".filters[" + std::to_string(index) + "]";
        xnote::notebook::tables::Filter filter;
        yyjson_val* col = member(item, "col");
        yyjson_val* op = member(item, "op");
        yyjson_val* value = member(item, "value");

        if (!yyjson_is_obj(item) || col == nullptr || op == nullptr || !yyjson_is_str(col) || !yyjson_is_str(op)) invalid(at, "must be {col, op, value}");
        checkColumn(table, str(col), at + ".col", false);
        filter.col = str(col);
        filter.op = str(op);
        if (!Cell::allows(find(table, filter.col)->type, filter.op)) invalid(at + ".op", "'" + filter.op + "' does not fit a " + Cell::typeName(find(table, filter.col)->type) + " column");
        if (value != nullptr && !yyjson_is_str(value)) invalid(at + ".value", "must be a text");
        if (value != nullptr && str(value).size() > Limits::filterValue) over(at + ".value", "over " + std::to_string(Limits::filterValue) + " bytes");
        filter.value = value == nullptr ? "" : str(value);
        view.filters.push_back(filter);
    }
}

void readSorts(yyjson_val* json, const Table& table, const std::string& path, View& view)
{
    yyjson_val* sorts = member(json, "sorts");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* item = nullptr;

    if (sorts == nullptr) return;
    if (!yyjson_is_arr(sorts)) invalid(path + ".sorts", "must be a list");
    if (yyjson_arr_size(sorts) > Limits::sorts) over(path + ".sorts", "over " + std::to_string(Limits::sorts) + " sorts");
    yyjson_arr_foreach(sorts, index, count, item) {
        const std::string at = path + ".sorts[" + std::to_string(index) + "]";
        xnote::notebook::tables::Sort sort;
        yyjson_val* col = member(item, "col");
        yyjson_val* dir = member(item, "dir");

        if (!yyjson_is_obj(item) || col == nullptr || !yyjson_is_str(col)) invalid(at, "must be {col, dir}");
        checkColumn(table, str(col), at + ".col", true);
        if (dir != nullptr && (!yyjson_is_str(dir) || (str(dir) != "asc" && str(dir) != "desc"))) invalid(at + ".dir", "must be asc or desc");
        sort.col = str(col);
        sort.desc = dir != nullptr && str(dir) == "desc";
        view.sorts.push_back(sort);
    }
}

void readGroup(yyjson_val* json, const Table& table, const std::string& path, View& view)
{
    yyjson_val* group = member(json, "groupBy");

    if (group == nullptr) return;
    if (!yyjson_is_str(group)) invalid(path + ".groupBy", "must be a column id");
    checkColumn(table, str(group), path + ".groupBy", false);
    if (!Cell::canGroup(find(table, str(group))->type)) column(path + ".groupBy", "a " + Cell::typeName(find(table, str(group))->type) + " column cannot group");
    view.groupBy = str(group);
}

// dateCol and cover: a column of one type
void checkTypedColumns(yyjson_val* json, const Table& table, const std::string& path)
{
    for (const std::pair<const char*, ColumnType>& pair: {std::pair<const char*, ColumnType>{"dateCol", ColumnType::Date}, std::pair<const char*, ColumnType>{"cover", ColumnType::File}}) {
        yyjson_val* one = member(json, pair.first);

        if (one == nullptr) continue;
        if (!yyjson_is_str(one)) invalid(path + "." + pair.first, "must be a column id");
        checkColumn(table, str(one), path + "." + pair.first, false);
        if (find(table, str(one))->type != pair.second) column(path + "." + pair.first, "must be a " + Cell::typeName(pair.second) + " column");
    }
}

// order and hidden: lists of column ids
void checkColumnLists(yyjson_val* json, const Table& table, const std::string& path)
{
    for (const char* key: {"order", "hidden"}) {
        yyjson_val* list = member(json, key);
        std::size_t index = 0;
        std::size_t count = 0;
        yyjson_val* item = nullptr;

        if (list == nullptr) continue;
        if (!yyjson_is_arr(list)) invalid(path + "." + key, "must be a list of column ids");
        if (yyjson_arr_size(list) > Limits::columns) over(path + "." + key, "over " + std::to_string(Limits::columns) + " columns");
        yyjson_arr_foreach(list, index, count, item) {
            if (!yyjson_is_str(item)) invalid(path + "." + key, "must be a list of column ids");
            checkColumn(table, str(item), path + "." + key, false);
            if (std::string(key) == "hidden" && str(item) == table.columns[0].id) column(path + ".hidden", "the title column is always shown");
        }
    }
}

void checkWidths(yyjson_val* json, const Table& table, const std::string& path)
{
    yyjson_val* widths = member(json, "widths");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* key = nullptr;
    yyjson_val* item = nullptr;

    if (widths == nullptr) return;
    if (!yyjson_is_obj(widths)) invalid(path + ".widths", "must be an object");
    yyjson_obj_foreach(widths, index, count, key, item) {
        checkColumn(table, str(key), path + ".widths", false);
        if (!yyjson_is_num(item) || yyjson_get_num(item) < 80 || yyjson_get_num(item) > 560) invalid(path + ".widths", "a width is a number from 80 to 560");
    }
}

void checkSums(yyjson_val* json, const Table& table, const std::string& path)
{
    yyjson_val* sum = member(json, "sum");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* key = nullptr;
    yyjson_val* item = nullptr;

    if (sum == nullptr) return;
    if (!yyjson_is_obj(sum)) invalid(path + ".sum", "must be an object");
    yyjson_obj_foreach(sum, index, count, key, item) {
        checkColumn(table, str(key), path + ".sum", false);
        if (!yyjson_is_str(item) || !Cell::allowsSummary(find(table, str(key))->type, str(item))) invalid(path + ".sum", "'" + str(key) + "': this summary does not fit the column");
    }
}

View readView(yyjson_val* json, const Table& table, const std::string& path)
{
    View view;
    yyjson_val* id = member(json, "id");
    yyjson_val* type = member(json, "type");
    yyjson_val* name = member(json, "name");

    if (!yyjson_is_obj(json)) invalid(path, "must be an object");
    if (id == nullptr || !yyjson_is_str(id) || !isName(str(id), Limits::id)) invalid(path + ".id", "must be 1 to 64 letters, digits, '_' or '-'");
    view.id = str(id);
    if (name == nullptr) invalid(path + ".name", "is required");
    textOrLang(name, path + ".name", Limits::choice, true);
    if (type == nullptr || !yyjson_is_str(type) || std::find(VIEW_TYPES.begin(), VIEW_TYPES.end(), str(type)) == VIEW_TYPES.end()) invalid(path + ".type", "must be table, cards, kanban or calendar");
    view.type = str(type);
    readFilters(json, table, path, view);
    readSorts(json, table, path, view);
    readGroup(json, table, path, view);
    checkTypedColumns(json, table, path);
    checkColumnLists(json, table, path);
    checkWidths(json, table, path);
    checkSums(json, table, path);
    return view;
}

std::string optionsJson(const Column& one)
{
    std::string out = "[";

    for (std::size_t i = 0; i < one.options.size(); i++) out += (i == 0 ? "" : ",") + Cell::quote(one.options[i]);
    return out + "]";
}

// ---------- Table write ---------- //
// The members of the table that are neither its columns nor its views
void checkHead(yyjson_val* root)
{
    yyjson_val* name = member(root, "name");
    yyjson_val* icon = member(root, "icon");
    yyjson_val* desc = member(root, "desc");

    if (yyjson_obj_get(root, "rows") != nullptr) invalid("rows", "rows are records of their own (kind rows), not a member of the table");
    if (name == nullptr) invalid("name", "is required");
    textOrLang(name, "name", Limits::choice, true);
    if (desc != nullptr) textOrLang(desc, "desc", DESC_MAX, false);
    if (icon != nullptr && (!yyjson_is_str(icon) || !isName(str(icon), 32))) invalid("icon", "must be an icon name: letters, digits, '_' or '-'");
}

// The column as written: the members it has, `options` cleaned and always there for a choice
std::string writtenColumn(yyjson_val* json, const Column& one)
{
    std::string out = "{";
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* key = nullptr;
    yyjson_val* item = nullptr;
    bool first = true;

    yyjson_obj_foreach(json, index, count, key, item) {
        if (str(key) == "options") continue;
        out += (first ? "" : ",") + Cell::quote(str(key)) + ":" + raw(item);
        first = false;
    }
    if (Cell::isChoice(one.type)) out += (first ? "" : ",") + std::string("\"options\":") + optionsJson(one);
    return out + "}";
}

// Check the columns, add them to `out`, give the `columns` text to store
std::string readColumns(yyjson_val* columns, Table& out)
{
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* item = nullptr;
    std::string text = "[";

    if (columns == nullptr || !yyjson_is_arr(columns) || yyjson_arr_size(columns) == 0) invalid("columns", "must be a list of at least one column");
    if (yyjson_arr_size(columns) > Limits::columns) over("columns", "over " + std::to_string(Limits::columns) + " columns");
    yyjson_arr_foreach(columns, index, count, item) {
        const std::string path = "columns[" + std::to_string(index) + "]";
        Column one = readColumn(item, path, true);
        yyjson_val* label = member(item, "name");

        if (find(out, one.id) != nullptr) invalid(path + ".id", "'" + one.id + "' is used twice");
        if (label == nullptr) invalid(path + ".name", "is required");
        textOrLang(label, path + ".name", Limits::choice, true);
        if (index == 0 && one.type != ColumnType::Text) column(path + ".type", "the title column is a text");
        if (one.type == ColumnType::Relation && item != nullptr && yyjson_obj_get(item, "target") == nullptr) one.target = "pages";
        out.columns.push_back(one);
        text += (index == 0 ? "" : ",") + writtenColumn(item, one);
    }
    return text + "]";
}

// A table write keeps the title column, every stored column and its type
void keptColumns(const Table& old, const Table& out)
{
    if (old.columns.empty() == false && out.columns[0].id != old.columns[0].id) column("columns[0]", "the title column cannot change");
    for (const Column& before: old.columns) {
        const Column* now = find(out, before.id);

        if (now == nullptr) column("columns", "'" + before.id + "' cannot be removed by a table write: use DELETE .../columns/" + before.id);
        if (now->type != before.type || (now->type == ColumnType::Relation && now->target != before.target)) column("columns", "'" + before.id + "' cannot change type by a table write: use POST .../columns/" + before.id + "/type");
    }
}

// The view as written: its members, `filters` and `sorts` always there
std::string writtenView(yyjson_val* json)
{
    std::string out = "{";
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* key = nullptr;
    yyjson_val* item = nullptr;
    bool first = true;

    yyjson_obj_foreach(json, index, count, key, item) {
        out += (first ? "" : ",") + Cell::quote(str(key)) + ":" + raw(item);
        first = false;
    }
    if (yyjson_obj_get(json, "filters") == nullptr) out += std::string(",\"filters\":[]");
    if (yyjson_obj_get(json, "sorts") == nullptr) out += std::string(",\"sorts\":[]");
    return out + "}";
}

// Check the views against the columns of `out`, add them to it, give the `views` text to store
std::string readViews(yyjson_val* views, Table& out)
{
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* item = nullptr;
    std::string text = "[";

    if (views == nullptr || !yyjson_is_arr(views) || yyjson_arr_size(views) == 0) invalid("views", "must be a list of at least one view");
    if (yyjson_arr_size(views) > Limits::views) over("views", "over " + std::to_string(Limits::views) + " views");
    yyjson_arr_foreach(views, index, count, item) {
        const std::string path = "views[" + std::to_string(index) + "]";
        View view = readView(item, out, path);

        if (std::any_of(out.views.begin(), out.views.end(), [&view](const View& other) {return other.id == view.id;})) invalid(path + ".id", "'" + view.id + "' is used twice");
        out.views.push_back(view);
        text += (index == 0 ? "" : ",") + writtenView(item);
    }
    return text + "]";
}

// The table as written: its members in order, `columns` and `views` cleaned
std::string writtenTable(yyjson_val* root, const std::string& columnsText, const std::string& viewsText)
{
    std::string out = "{";
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* key = nullptr;
    yyjson_val* item = nullptr;
    bool first = true;

    yyjson_obj_foreach(root, index, count, key, item) {
        const std::string name = str(key);

        out += (first ? "" : ",") + Cell::quote(name) + ":";
        out += name == "columns" ? columnsText : name == "views" ? viewsText : raw(item);
        first = false;
    }
    return out + "}";
}

}

// ---------- Ids ---------- //
bool xnote::notebook::tables::TableCheck::isTableId(const std::string_view id) // xstyle: ignore CPP-SINGLE-STATEMENT (uses a file-local helper)
{
    return isName(id, Limits::id);
}

bool xnote::notebook::tables::TableCheck::isRowPart(const std::string_view id) // xstyle: ignore CPP-SINGLE-STATEMENT (uses a file-local helper)
{
    return isName(id, Limits::id - 1);
}

std::string xnote::notebook::tables::TableCheck::tableOf(const std::string_view rowId)
{
    const std::size_t at = rowId.find('.');

    return at == std::string_view::npos ? "" : std::string(rowId.substr(0, at));
}

// ---------- Table ---------- //
xnote::notebook::tables::Table xnote::notebook::tables::TableCheck::parse(const std::string_view json, const std::string& id)
{
    Doc doc(json, Limits::table * 4);
    Table table;
    yyjson_val* columns = member(doc.root, "columns");
    yyjson_val* views = member(doc.root, "views");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* item = nullptr;

    table.id = id;
    if (columns != nullptr && yyjson_is_arr(columns))
        yyjson_arr_foreach(columns, index, count, item) table.columns.push_back(readColumn(item, "columns[" + std::to_string(index) + "]", false));
    if (views != nullptr && yyjson_is_arr(views))
        yyjson_arr_foreach(views, index, count, item) {
            try {
                table.views.push_back(readView(item, table, "views[" + std::to_string(index) + "]"));
            } catch (const utils::exception::IException&) { /* a stored view that no longer fits: the query ignores it */ }
        }
    return table;
}

std::string xnote::notebook::tables::TableCheck::table(const std::string_view json, const Table* old, Table& out)
{
    Doc doc(json, Limits::table);

    out = Table();
    checkHead(doc.root);
    const std::string columnsText = readColumns(member(doc.root, "columns"), out);

    if (old != nullptr) keptColumns(*old, out);
    const std::string viewsText = readViews(member(doc.root, "views"), out);
    const std::string result = writtenTable(doc.root, columnsText, viewsText);

    if (result.size() > Limits::table) over("data", "over " + std::to_string(Limits::table) + " bytes");
    return result;
}

// ---------- Rows ---------- //
std::string xnote::notebook::tables::TableCheck::row(const Table& table, const std::string_view json)
{
    Doc doc(json, Limits::row);
    yyjson_val* cells = member(doc.root, "cells");
    yyjson_val* owner = member(doc.root, "table");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* key = nullptr;
    yyjson_val* item = nullptr;
    std::string out = "{\"table\":" + Cell::quote(table.id) + ",\"cells\":{";
    bool first = true;

    if (owner == nullptr || !yyjson_is_str(owner) || str(owner) != table.id) invalid("table", "must be the id of the table of the row ('" + table.id + "')");
    if (cells != nullptr && !yyjson_is_obj(cells)) invalid("cells", "must be an object {column: value}");
    if (cells != nullptr) {
        yyjson_obj_foreach(cells, index, count, key, item) {
            const std::string id = str(key);
            const Column* one = find(table, id);
            Value value;

            if (one == nullptr) column("cells." + id, "'" + id + "' is not a column of the table");
            value = Cell::check(*one, Cell::read(item, id), one == &table.columns[0]);
            if (Cell::isEmpty(value)) continue;
            out += (first ? "" : ",") + Cell::quote(id) + ":" + Cell::json(value);
            first = false;
        }
    }
    out += "}";
    index = 0;
    yyjson_obj_foreach(doc.root, index, count, key, item) {
        const std::string name = str(key);

        if (name == "table" || name == "cells") continue;
        out += "," + Cell::quote(name) + ":" + raw(item);
    }
    out += "}";
    if (out.size() > Limits::row) over("data", "over " + std::to_string(Limits::row) + " bytes");
    return out;
}

xnote::notebook::tables::Row xnote::notebook::tables::TableCheck::readRow(const Table& table, const xnote::storage::Record& record)
{
    Row row;
    yyjson_doc* doc = yyjson_read(record.data.data(), record.data.size(), YYJSON_READ_NOFLAG);
    yyjson_val* cells = doc == nullptr ? nullptr : member(yyjson_doc_get_root(doc), "cells");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* key = nullptr;
    yyjson_val* item = nullptr;

    row.record = record;
    if (cells != nullptr && yyjson_is_obj(cells)) {
        yyjson_obj_foreach(cells, index, count, key, item) {
            const std::string id = str(key);

            if (find(table, id) == nullptr) continue;
            try {
                Value value = Cell::check(*find(table, id), Cell::read(item, id), false); // a stored cell of the wrong type counts as empty

                if (!Cell::isEmpty(value)) row.cells[id] = std::move(value);
            } catch (const utils::exception::IException&) { /* a stored cell of a wrong shape counts as empty */ }
        }
    }
    yyjson_doc_free(doc);
    return row;
}

std::string xnote::notebook::tables::TableCheck::title(const Table& table, const Row& row, const std::string& lang)
{
    if (table.columns.empty()) return "";
    const auto found = row.cells.find(table.columns[0].id);

    return found == row.cells.end() ? "" : Cell::text(table.columns[0], found->second, lang, nullptr);
}
