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
##  @file RowEngine.cpp

File Description:
##  Query of the rows of a table: filters, search words, stable sorts, groups, summaries and paging on typed values
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/tables/RowEngine.hpp"
#include <unordered_set>
#include <string_view>
#include <algorithm>
#include <optional>
#include <cstdlib>
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <cmath>
#include <map>

namespace {

using xnote::notebook::tables::Cell;
using xnote::notebook::tables::Column;
using xnote::notebook::tables::ColumnType;
using xnote::notebook::tables::Filter;
using xnote::notebook::tables::Limits;
using xnote::notebook::tables::Row;
using xnote::notebook::tables::RowQuery;
using xnote::notebook::tables::Sort;
using xnote::notebook::tables::Table;
using xnote::notebook::tables::Value;
using xnote::notebook::tables::View;

// ---------- Errors ---------- //
[[noreturn]] void query(const std::string_view rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookTableQuery, std::string(rule));
}

[[noreturn]] void unknown(const std::string_view id)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookTableColumn, "'" + std::string(id) + "' is not a column of this table");
}

const Column* find(const Table& table, const std::string_view id)
{
    for (const Column& one: table.columns)
        if (one.id == id) return &one;
    return nullptr;
}

// ---------- Days ---------- //
long daysFromCivil(long year, const long month, const long day)
{
    year -= month <= 2;
    const long era = (year >= 0 ? year : year - 399) / 400;
    const long yoe = year - era * 400;
    const long doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;

    return era * 146097 + doe - 719468;
}

std::string civilFromDays(long days)
{
    days += 719468;
    const long era = (days >= 0 ? days : days - 146096) / 146097;
    const long doe = days - era * 146097;
    const long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long year = yoe + era * 400;
    const long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long mp = (5 * doy + 2) / 153;
    const long day = doy - (153 * mp + 2) / 5 + 1;
    const long month = mp < 10 ? mp + 3 : mp - 9;
    char buffer[16];

    year += month <= 2;
    std::snprintf(buffer, sizeof(buffer), "%04ld-%02ld-%02ld", year, month, day);
    return buffer;
}

// ---------- Compiled filters ---------- //
struct Compiled {
    const Column* column = nullptr;
    std::string op;
    std::string value;   // as typed (exact compare)
    std::string folded;  // folded text
    double number = 0.0;
};

std::optional<double> toNumber(const std::string& text)
{
    char* end = nullptr;
    const double value = std::strtod(text.c_str(), &end);

    if (text.empty() || end != text.c_str() + text.size() || !std::isfinite(value)) return std::nullopt;
    return value;
}

Compiled compile(const Table& table, const Filter& filter, const std::string& today)
{
    Compiled out;
    const bool bare = filter.op == "empty" || filter.op == "notempty";

    out.column = find(table, filter.col);
    if (out.column == nullptr) unknown(filter.col);
    if (!Cell::allows(out.column->type, filter.op)) query("the operator '" + filter.op + "' does not fit a " + Cell::typeName(out.column->type) + " column");
    if (filter.value.size() > Limits::filterValue) query("a filter value is over " + std::to_string(Limits::filterValue) + " bytes");
    out.op = filter.op;
    out.value = filter.value;
    if (bare) return out;
    switch (out.column->type) {
        case ColumnType::Text:
        case ColumnType::Url:
            out.folded = Cell::fold(filter.value);
            break;
        case ColumnType::Number:
        case ColumnType::Rating: {
            const std::optional<double> number = toNumber(filter.value);

            if (!number) query("'" + filter.value + "' is not a number");
            out.number = *number;
            break;
        }
        case ColumnType::Date: {
            std::string day = filter.value;

            if (day.rfind("today", 0) == 0) {
                const std::string rest = day.substr(5);
                const std::optional<double> days = rest.empty() ? std::optional<double>(0.0) : toNumber(rest[0] == '+' ? rest.substr(1) : rest);

                if (!days || (!rest.empty() && rest[0] != '+' && rest[0] != '-')) query("'" + filter.value + "' is not a date");
                day = xnote::notebook::tables::RowEngine::addDays(today, static_cast<long>(*days));
            }
            if (!Cell::isDay(day)) query("'" + filter.value + "' is not a date YYYY-MM-DD");
            out.value = day;
            break;
        }
        case ColumnType::Checkbox:
            if (filter.value != "true" && filter.value != "false") query("a checkbox filter is true or false");
            break;
        default:
            break;
    }
    return out;
}

// ---------- Matching ---------- //
std::string textOf(const Column& column, const Row& row, const std::string& lang, const xnote::notebook::tables::Labels& labels)
{
    const auto found = row.cells.find(column.id);

    return found == row.cells.end() ? "" : Cell::text(column, found->second, lang, labels);
}

bool matches(const Compiled& filter, const Row& row, const std::string& lang)
{
    const Column& column = *filter.column;
    const auto found = row.cells.find(column.id);
    const bool empty = found == row.cells.end();
    const Value none;
    const Value& value = empty ? none : found->second;
    const std::string& op = filter.op;

    if (op == "empty") return empty;
    if (op == "notempty") return !empty;
    switch (column.type) {
        case ColumnType::Text:
        case ColumnType::Url: {
            if (op == "contains") {
                if (empty) return false;
                if (value.kind == Value::Kind::Lang) {
                    for (const std::pair<const std::string, std::string>& entry: value.langs)
                        if (Cell::fold(entry.second).find(filter.folded) != std::string::npos) return true;
                    return false;
                }
                return Cell::fold(value.text).find(filter.folded) != std::string::npos;
            }
            const bool same = !empty && Cell::fold(Cell::text(column, value, lang, nullptr)) == filter.folded;

            return op == "eq" ? same : !same;
        }
        case ColumnType::Number:
        case ColumnType::Rating: {
            const bool isRating = column.type == ColumnType::Rating;

            if (empty && !isRating) return op == "neq";
            const double number = empty ? 0.0 : value.number;

            if (op == "eq") return number == filter.number;
            if (op == "neq") return number != filter.number;
            if (op == "gt") return number > filter.number;
            if (op == "gte") return number >= filter.number;
            if (op == "lt") return number < filter.number;
            return number <= filter.number;
        }
        case ColumnType::Select:
        case ColumnType::Person:
            if (op == "is") return !empty && value.text == filter.value;
            return empty || value.text != filter.value; // neq
        case ColumnType::Multiselect:
        case ColumnType::Relation:
        case ColumnType::File: {
            const bool has = !empty && std::find(value.list.begin(), value.list.end(), filter.value) != value.list.end();

            return op == "has" ? has : !has;
        }
        case ColumnType::Date:
            if (empty) return false;
            if (op == "is") return value.text == filter.value;
            if (op == "before") return value.text < filter.value;
            return value.text > filter.value; // after
        case ColumnType::Checkbox:
            return (!empty && value.flag) == (filter.value == "true");
    }
    return false;
}

// ---------- Sorting ---------- //
int natural(const std::string& a, const std::string& b)
{
    std::size_t i = 0;
    std::size_t j = 0;

    while (i < a.size() && j < b.size()) {
        if (a[i] >= '0' && a[i] <= '9' && b[j] >= '0' && b[j] <= '9') {
            std::size_t ei = i;
            std::size_t ej = j;

            while (ei < a.size() && a[ei] >= '0' && a[ei] <= '9') ei++;
            while (ej < b.size() && b[ej] >= '0' && b[ej] <= '9') ej++;
            std::size_t si = i;
            std::size_t sj = j;
            while (si + 1 < ei && a[si] == '0') si++;
            while (sj + 1 < ej && b[sj] == '0') sj++;
            if (ei - si != ej - sj) return ei - si < ej - sj ? -1 : 1;
            const int cmp = a.compare(si, ei - si, b, sj, ej - sj);

            if (cmp != 0) return cmp < 0 ? -1 : 1;
            i = ei;
            j = ej;
        } else {
            if (a[i] != b[j]) return static_cast<unsigned char>(a[i]) < static_cast<unsigned char>(b[j]) ? -1 : 1;
            i++;
            j++;
        }
    }
    if (i == a.size() && j == b.size()) return 0;
    return i == a.size() ? -1 : 1;
}

struct SortKey {
    const Column* column = nullptr;   // null: @created / @updated
    std::string time;                 // "@created" or "@updated"
    bool desc = false;
};

class Sorter {
    private:
        std::vector<SortKey> _keys;
        std::string _lang;
        const xnote::notebook::tables::Labels& _labels;
        std::map<std::pair<const Row*, std::size_t>, std::string> _folded; // cache of folded texts

        const std::string& folded(const SortKey& key, const std::size_t index, const Row& row)
        {
            const std::pair<const Row*, std::size_t> at = std::make_pair(&row, index);
            auto found = this->_folded.find(at);

            if (found == this->_folded.end()) found = this->_folded.emplace(at, Cell::fold(textOf(*key.column, row, this->_lang, this->_labels))).first;
            return found->second;
        }

    public:
        Sorter& operator=(const Sorter& other) = delete;
        Sorter(const Sorter& other) = delete;

        Sorter(const Table& table, const std::vector<Sort>& sorts, const std::string& lang, const xnote::notebook::tables::Labels& labels): _lang{lang}, _labels{labels}
        {
            for (const Sort& sort: sorts) {
                SortKey key;

                key.desc = sort.desc;
                if (sort.col == "@created" || sort.col == "@updated") key.time = sort.col;
                else {
                    key.column = find(table, sort.col);
                    if (key.column == nullptr) unknown(sort.col);
                }
                this->_keys.push_back(key);
            }
        }

        // true when a goes before b
        bool before(const Row& a, const Row& b)
        {
            for (std::size_t i = 0; i < this->_keys.size(); i++) {
                const SortKey& key = this->_keys[i];
                int cmp = 0;

                if (key.column == nullptr) {
                    const std::int64_t x = key.time == "@created" ? a.record.created : a.record.updated;
                    const std::int64_t y = key.time == "@created" ? b.record.created : b.record.updated;

                    cmp = x < y ? -1 : (x > y ? 1 : 0);
                } else {
                    const Column& column = *key.column;
                    const bool ea = a.cells.find(column.id) == a.cells.end();
                    const bool eb = b.cells.find(column.id) == b.cells.end();

                    if (column.type == ColumnType::Checkbox) {
                        cmp = static_cast<int>(!ea) - static_cast<int>(!eb);
                    } else if (ea != eb) { // empty values last, whatever the direction
                        return eb;
                    } else if (!ea) {
                        const Value& x = a.cells.find(column.id)->second;
                        const Value& y = b.cells.find(column.id)->second;

                        switch (column.type) {
                            case ColumnType::Number:
                            case ColumnType::Rating:
                                cmp = x.number < y.number ? -1 : (x.number > y.number ? 1 : 0);
                                break;
                            case ColumnType::Date:
                                cmp = x.text < y.text ? -1 : (x.text > y.text ? 1 : 0);
                                break;
                            case ColumnType::Select: {
                                const auto px = std::find(column.options.begin(), column.options.end(), x.text);
                                const auto py = std::find(column.options.begin(), column.options.end(), y.text);
                                const bool ix = px != column.options.end();
                                const bool iy = py != column.options.end();

                                if (ix && iy) cmp = px < py ? -1 : (px > py ? 1 : 0);
                                else if (ix != iy) cmp = ix ? -1 : 1;
                                else cmp = natural(this->folded(key, i, a), this->folded(key, i, b));
                                break;
                            }
                            default:
                                cmp = natural(this->folded(key, i, a), this->folded(key, i, b));
                        }
                    }
                }
                if (cmp != 0) return key.desc ? cmp > 0 : cmp < 0;
            }
            return false;
        }
};

// ---------- Groups ---------- //
std::vector<std::string> keysOf(const Column& column, const Row& row)
{
    const auto found = row.cells.find(column.id);
    const bool empty = found == row.cells.end();

    switch (column.type) {
        case ColumnType::Checkbox: return {!empty && found->second.flag ? "true" : "false"};
        case ColumnType::Rating: return {empty ? "0" : Cell::number(found->second.number)};
        case ColumnType::Multiselect:
            if (empty || found->second.list.empty()) return {""};
            return found->second.list;
        default: return {empty ? "" : found->second.text};
    }
}

std::vector<std::string> orderOf(const Column& column, const std::vector<const Row*>& rows)
{
    std::vector<std::string> order;

    if (column.type == ColumnType::Checkbox) return {"true", "false"};
    if (column.type == ColumnType::Rating) return {"5", "4", "3", "2", "1", "0"};
    order = column.options;
    for (const Row* row: rows)
        for (const std::string& key: keysOf(column, *row))
            if (!key.empty() && std::find(order.begin(), order.end(), key) == order.end()) order.push_back(key);
    order.push_back("");
    return order;
}

// ---------- Summaries ---------- //
std::string round2(const double value)
{
    return Cell::number(std::round(value * 100.0) / 100.0);
}

std::string summarize(const Column& column, const std::vector<const Row*>& rows, const std::string& kind)
{
    std::vector<const Value*> filled;
    std::vector<double> numbers;
    double sum = 0.0;

    for (const Row* row: rows) {
        const auto found = row->cells.find(column.id);

        if (found == row->cells.end()) continue;
        filled.push_back(&found->second);
        if (found->second.kind == Value::Kind::Number) {
            numbers.push_back(found->second.number);
            sum += found->second.number;
        }
    }
    if (kind == "count") return std::to_string(filled.size());
    if (kind == "empty") return std::to_string(rows.size() - filled.size());
    if (kind == "checked") return std::to_string(filled.size());
    if (kind == "unique") {
        std::unordered_set<std::string> seen;

        for (const Value* value: filled) {
            if (value->kind == Value::Kind::List) seen.insert(value->list.begin(), value->list.end());
            else seen.insert(Cell::text(column, *value, "", nullptr));
        }
        return std::to_string(seen.size());
    }
    if (kind == "sum") return round2(sum);
    if (numbers.empty() && filled.empty()) return "null";
    if (kind == "average") return numbers.empty() ? "null" : round2(sum / static_cast<double>(numbers.size()));
    if (kind == "min") return numbers.empty() ? "null" : Cell::number(*std::min_element(numbers.begin(), numbers.end()));
    if (kind == "max") return numbers.empty() ? "null" : Cell::number(*std::max_element(numbers.begin(), numbers.end()));
    if (kind == "earliest" || kind == "latest") {
        std::vector<std::string> days;

        for (const Value* value: filled) days.push_back(value->text);
        if (days.empty()) return "null";
        return Cell::quote(kind == "earliest" ? *std::min_element(days.begin(), days.end()) : *std::max_element(days.begin(), days.end()));
    }
    return "null";
}

// ---------- Steps of a query ---------- //
// The view asked for, nullptr when none is
const View* viewOf(const Table& table, const std::string& id)
{
    const View* view = nullptr;

    if (id.empty()) return view;
    for (const View& one: table.views)
        if (one.id == id) view = &one;
    if (view == nullptr) query("unknown view '" + id + "'");
    return view;
}

// The folded words of q
std::vector<std::string> searchWords(const std::string& q)
{
    std::vector<std::string> words;

    if (q.size() > Limits::query) query("q is over " + std::to_string(Limits::query) + " bytes");
    const std::string folded = Cell::fold(q);
    std::size_t from = 0;

    while (from < folded.size()) {
        const std::size_t at = folded.find(' ', from);

        words.push_back(folded.substr(from, at == std::string::npos ? std::string::npos : at - from));
        if (at == std::string::npos) break;
        from = at + 1;
    }
    if (words.size() > Limits::words) query("over " + std::to_string(Limits::words) + " words in q");
    return words;
}

// The column the rows are grouped by, nullptr without a group
const Column* groupColumnOf(const Table& table, const std::string& group)
{
    if (group.empty()) return nullptr;
    const Column* column = find(table, group);

    if (column == nullptr) unknown(group);
    if (!Cell::canGroup(column->type)) query("a " + Cell::typeName(column->type) + " column cannot group");
    return column;
}

// The shown columns and the summaries asked must fit the table
void checkAsked(const Table& table, const RowQuery& request)
{
    for (const std::string& col: request.cols)
        if (find(table, col) == nullptr) unknown(col);
    for (const std::pair<std::string, std::string>& sum: request.sums) {
        const Column* column = find(table, sum.first);

        if (column == nullptr) unknown(sum.first);
        if (!Cell::allowsSummary(column->type, sum.second)) query("the summary '" + sum.second + "' does not fit a " + Cell::typeName(column->type) + " column");
    }
}

// Every search word is in the texts of the row
bool holdsWords(const Table& table, const Row& row, const std::vector<std::string>& words, const std::string& lang, const xnote::notebook::tables::Labels& labels)
{
    std::string hay;

    for (const Column& column: table.columns) {
        const auto found = row.cells.find(column.id);

        if (found == row.cells.end()) continue;
        if (found->second.kind == Value::Kind::Lang) {
            for (const std::pair<const std::string, std::string>& entry: found->second.langs) hay += Cell::fold(entry.second) + "\n";
        } else hay += Cell::fold(Cell::text(column, found->second, lang, labels)) + "\n";
    }
    return std::all_of(words.begin(), words.end(), [&hay](const std::string& word) {return hay.find(word) != std::string::npos;});
}

// The rows that pass every filter and hold every word, in their order
std::vector<const Row*> keptRows(const Table& table, const std::vector<Row>& rows, const std::vector<Compiled>& filters, const std::vector<std::string>& words, const std::string& lang, const xnote::notebook::tables::Labels& labels)
{
    std::vector<const Row*> kept;

    for (const Row& row: rows) {
        bool keep = std::all_of(filters.begin(), filters.end(), [&](const Compiled& one) {return matches(one, row, lang);});

        if (keep && !words.empty()) keep = holdsWords(table, row, words, lang, labels);
        if (keep) kept.push_back(&row);
    }
    return kept;
}

// Count the groups of the answer; with a key, keep the rows of that lane only
void groupRows(const Column& column, const std::optional<std::string>& key, std::vector<const Row*>& kept, xnote::notebook::tables::RowAnswer& answer)
{
    answer.grouped = true;
    for (const std::string& name: orderOf(column, kept)) {
        xnote::notebook::tables::RowGroup one;

        one.key = name;
        for (const Row* row: kept) {
            const std::vector<std::string> keys = keysOf(column, *row);

            if (std::find(keys.begin(), keys.end(), name) != keys.end()) one.count++;
        }
        answer.groups.push_back(one);
    }
    if (!key) return;
    std::vector<const Row*> lane;

    for (const Row* row: kept) {
        const std::vector<std::string> keys = keysOf(column, *row);

        if (std::find(keys.begin(), keys.end(), *key) != keys.end()) lane.push_back(row);
    }
    kept = lane;
}

// The record of a row as answered: the title and the asked columns only, every cell when none is asked
xnote::storage::Record shownRecord(const Table& table, const Row& row, const std::vector<std::string>& cols)
{
    xnote::storage::Record record = row.record;
    std::string cells;

    if (cols.empty()) return record;
    for (const Column& column: table.columns) {
        const auto found = row.cells.find(column.id);
        const bool asked = std::find(cols.begin(), cols.end(), column.id) != cols.end() || column.id == table.columns[0].id;

        if (!asked || found == row.cells.end()) continue;
        cells += (cells.empty() ? "" : ",") + Cell::quote(column.id) + ":" + Cell::json(found->second);
    }
    record.data = "{\"table\":" + Cell::quote(table.id) + ",\"cells\":{" + cells + "}}";
    return record;
}

}

// ---------- Parameters ---------- //
xnote::notebook::tables::Filter xnote::notebook::tables::RowEngine::parseFilter(const std::string_view spec)
{
    Filter filter;
    const std::size_t first = spec.find(':');
    const std::size_t second = first == std::string_view::npos ? first : spec.find(':', first + 1);

    if (first == std::string_view::npos || first == 0) query("a filter is <column>:<operator>[:<value>]");
    filter.col = std::string(spec.substr(0, first));
    if (second == std::string_view::npos) filter.op = std::string(spec.substr(first + 1));
    else {
        filter.op = std::string(spec.substr(first + 1, second - first - 1));
        filter.value = std::string(spec.substr(second + 1));
    }
    return filter;
}

xnote::notebook::tables::Sort xnote::notebook::tables::RowEngine::parseSort(const std::string_view spec)
{
    Sort sort;
    const std::size_t at = spec.rfind(':');
    const std::string dir = at == std::string_view::npos ? "asc" : std::string(spec.substr(at + 1));

    if (spec.empty() || (dir != "asc" && dir != "desc")) query("a sort is <column>:<asc|desc>");
    sort.col = std::string(at == std::string_view::npos ? spec : spec.substr(0, at));
    sort.desc = dir == "desc";
    return sort;
}

std::pair<std::string, std::string> xnote::notebook::tables::RowEngine::parseSum(const std::string_view spec)
{
    const std::size_t at = spec.rfind(':');

    if (at == std::string_view::npos || at == 0 || at + 1 >= spec.size()) query("a summary is <column>:<kind>");
    return {std::string(spec.substr(0, at)), std::string(spec.substr(at + 1))};
}

std::string xnote::notebook::tables::RowEngine::addDays(const std::string_view day, const long days) // xstyle: ignore CPP-SINGLE-STATEMENT (uses a file-local helper)
{
    return civilFromDays(daysFromCivil(std::stol(std::string(day.substr(0, 4))), std::stol(std::string(day.substr(5, 2))), std::stol(std::string(day.substr(8, 2)))) + days);
}

// ---------- Run ---------- //
xnote::notebook::tables::RowAnswer xnote::notebook::tables::RowEngine::run(const Table& table, const std::vector<Row>& rows, const RowQuery& request, const xnote::notebook::tables::Labels& labels, const std::uint64_t tableRev)
{
    RowAnswer answer;
    std::vector<Compiled> compiled;
    std::string group = request.group;
    const std::string today = request.today.empty() ? Cell::today() : request.today;

    if (request.limit < 1 || request.limit > 1000) query("limit is 1 to 1000");
    if (!request.today.empty() && !Cell::isDay(request.today)) query("today is a date YYYY-MM-DD");
    const View* view = viewOf(table, request.view);
    const std::vector<Filter> filters = request.filters ? *request.filters : (view != nullptr ? view->filters : std::vector<Filter>());
    const std::vector<Sort> sorts = request.sorts ? *request.sorts : (view != nullptr ? view->sorts : std::vector<Sort>());

    if (filters.size() > Limits::filters) query("over " + std::to_string(Limits::filters) + " filters");
    if (sorts.size() > Limits::sorts) query("over " + std::to_string(Limits::sorts) + " sorts");
    if (group.empty() && view != nullptr && view->type == "kanban" && !view->groupBy.empty()) group = view->groupBy;
    for (const Filter& filter: filters) compiled.push_back(compile(table, filter, today));
    const std::vector<std::string> words = searchWords(request.q);
    const Column* groupColumn = groupColumnOf(table, group);

    checkAsked(table, request);
    std::vector<const Row*> kept = keptRows(table, rows, compiled, words, request.lang, labels);
    // sort: stable, empty values last
    if (!sorts.empty()) {
        Sorter sorter(table, sorts, request.lang, labels);

        std::stable_sort(kept.begin(), kept.end(), [&sorter](const Row* a, const Row* b) {return sorter.before(*a, *b);});
    }
    // summaries and groups: on every matching row
    for (const std::pair<std::string, std::string>& sum: request.sums) {
        if (sum.second == "none") continue;
        answer.summaries.emplace_back(sum.first, summarize(*find(table, sum.first), kept, sum.second));
    }
    if (groupColumn != nullptr) groupRows(*groupColumn, request.key, kept, answer);
    else if (request.key) query("key needs a group");
    answer.total = kept.size();
    answer.tableRows = rows.size();
    answer.tableRev = tableRev;
    // page
    const std::size_t from = std::min(request.offset, kept.size());
    const std::size_t to = std::min(kept.size(), from + request.limit);

    for (std::size_t i = from; i < to; i++) answer.rows.push_back(shownRecord(table, *kept[i], request.cols));
    answer.next = to < kept.size() ? to : 0;
    return answer;
}
