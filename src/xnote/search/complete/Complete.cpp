/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 07/12/2026 by @author Tsukini

File Name:
##  @file Complete.cpp

File Description:
##  Completion of one base: words, titles, tags, people, sections and filter values
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/search/complete/Complete.hpp"
#include "xnote/search/Extract.hpp"
#include "xnote/search/Engine.hpp"
#include "xnote/search/Index.hpp"
#include "xnote/search/Match.hpp"
#include "xnote/search/Text.hpp"
#include "xnote/storage/Sql.hpp"
#include <string_view>
#include <algorithm>
#include <optional>
#include <cstddef>
#include <string>
#include <vector>
#include <map>

#define XNOTE_COMPLETE_TAG_ROWS 2000 // index rows read by a tag completion with a prefix
#define XNOTE_COMPLETE_PATH_MAX 4
#define XNOTE_COMPLETE_PROP_MAX 64

/* ------------------------------- helpers ------------------------------- */

namespace {

using xnote::search::complete::Item;

// The table of a row (its columns) as the SQL of the triggers gives it, else NULL
const char* PARENT = "CASE WHEN r.kind = 'rows' THEN (SELECT t.data FROM records t WHERE t.kind = 'tables' AND t.id = json_extract(r.data, '$.table') AND t.deleted = 0) END";

// SQL of the allow list: 'pages', 'journal', ...
std::string allowed_list(void)
{
    std::string out;

    for (const std::string& kind: xnote::search::Extract::kinds())
        out += (out.empty() ? "'" : ", '") + kind + "'";
    return out;
}

// FTS5 string: the text between double quotes, the quotes doubled
std::string quote(const std::string_view text)
{
    std::string out = "\"";

    for (const char c: text)
        out += c == '"' ? std::string("\"\"") : std::string(1, c);
    return out + "\"";
}

// A damaged index answers SearchIndexDamaged, like the engine
template <typename Fn, typename R = std::invoke_result_t<Fn>>
R guarded(Fn fn)
{
    try {
        return fn();
    } catch (const utils::exception::IException& e) {
        if (e.getCode() == static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::StorageBaseInvalid))
            throw utils::exception::ErrorException(utils::exception::ExternalCode::SearchIndexDamaged, "rebuild the index");
        throw;
    }
}

// The ranges of `q` in `text` when it starts a word of it (or `q` is empty); none when it does not
std::optional<std::vector<xnote::search::Range>> prefix_match(const std::string_view q, const std::string& text)
{
    if (xnote::search::Text::tokens(q).empty()) return std::vector<xnote::search::Range>();
    const std::optional<xnote::search::Score> score = xnote::search::Match::match(q, text);

    if (!score || score->tier < xnote::search::Tier::Word) return std::nullopt;
    return score->ranges;
}

// Counted texts (the first spelling kept, keyed by the folded text) -> items matching `q`, most counted first
std::vector<Item> ranked(const std::map<std::string, std::pair<std::string, std::size_t>>& counts, const std::string_view q, const std::size_t limit)
{
    std::vector<Item> out;

    for (const auto &[key, value]: counts) {
        const std::optional<std::vector<xnote::search::Range>> ranges = prefix_match(q, value.first);

        if (!ranges) continue;
        Item item;

        item.text = value.first;
        item.count = value.second;
        item.ranges = *ranges;
        out.push_back(std::move(item));
    }
    std::stable_sort(out.begin(), out.end(), [](const Item& a, const Item& b) {return *a.count != *b.count ? *a.count > *b.count : a.text < b.text;});
    if (out.size() > limit) out.resize(limit);
    return out;
}

void count(std::map<std::string, std::pair<std::string, std::size_t>>& counts, const std::string& text)
{
    const std::string key = xnote::search::Text::fold(text);

    if (key.empty()) return;
    std::pair<std::string, std::size_t>& slot = counts[key];

    if (slot.first.empty()) slot.first = text;
    ++slot.second;
}

}

/* ------------------------------- parse ------------------------------- */

std::optional<xnote::search::complete::Field> xnote::search::complete::Complete::field(const std::string_view name)
{
    static const std::map<std::string_view, xnote::search::complete::Field> fields = {{"", Field::Word}, {"word", Field::Word}, {"title", Field::Title}, {"tag", Field::Tag},
        {"person", Field::Person}, {"section", Field::Section}, {"value", Field::Value}};
    const auto found = fields.find(name);

    if (found == fields.end()) return std::nullopt;
    return found->second;
}

std::vector<std::string> xnote::search::complete::Complete::path(const std::string_view prop)
{
    std::vector<std::string> out;
    std::string name;

    if (prop.empty() || prop.size() > XNOTE_COMPLETE_PROP_MAX) return {};
    for (const char c: std::string(prop) + ".") {
        if (c != '.') {
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return {};
            name += c;
            continue;
        }
        if (name.empty() || out.size() == XNOTE_COMPLETE_PATH_MAX) return {};
        out.push_back(name);
        name.clear();
    }
    return out;
}

/* ------------------------------- fields ------------------------------- */

std::vector<xnote::search::complete::Item> xnote::search::complete::Complete::words(const std::string_view q, const std::size_t limit) const
{
    const std::vector<std::string> tokens = xnote::search::Text::tokens(q);
    std::vector<Item> out;

    if (tokens.empty()) return out;
    for (const xnote::search::Term& term: xnote::search::Engine(this->_base).terms(q, limit)) {
        Item item;

        item.text = term.term;
        item.count = term.df;
        item.ranges.push_back({0, std::min(xnote::search::Text::utf16Length(tokens.back()), xnote::search::Text::utf16Length(term.term))});
        out.push_back(std::move(item));
    }
    return out;
}

std::vector<xnote::search::complete::Item> xnote::search::complete::Complete::titles(const std::string_view q, const std::vector<std::string>& kinds, const std::size_t limit) const
{
    std::vector<Item> out;

    if (xnote::search::Text::tokens(q).empty()) return out;
    for (xnote::search::Result& result: xnote::search::Engine(this->_base).titles(q, kinds, limit)) {
        Item item;

        item.text = std::move(result.title.text);
        item.ranges = std::move(result.title.ranges);
        item.kind = std::move(result.kind);
        item.id = std::move(result.id);
        item.tier = result.tier;
        out.push_back(std::move(item));
    }
    return out;
}

std::vector<xnote::search::complete::Item> xnote::search::complete::Complete::tags(const std::string_view q, const std::size_t limit) const
{
    sqlite3* db = this->_base.getHandle();
    const std::string folded = xnote::search::Text::fold(q);

    return guarded([&]() {
        std::map<std::string, std::pair<std::string, std::size_t>> counts;
        const std::string select = std::string("SELECT r.kind, r.data, ") + PARENT + " FROM records r WHERE ";

        if (!this->_base.isReadOnly()) (void)xnote::search::Index::flush(db);
        if (folded.empty()) { // the most used: the most recent records
            xnote::storage::Statement statement(db, select + "r.deleted = 0 AND r.kind IN (" + allowed_list() + ") ORDER BY r.updated DESC LIMIT " + std::to_string(XNOTE_COMPLETE_VALUES));

            while (statement.step())
                for (const std::string& tag: xnote::search::Extract::tags(statement.text(0), statement.text(1), statement.text(2)))
                    count(counts, tag);
        } else { // the records whose tags field has a word starting with the prefix, through the index
            xnote::storage::Statement statement(db, select + "r.seq IN (SELECT sr.seq FROM search JOIN search_rows sr ON sr.row = search.rowid WHERE search MATCH ?1 LIMIT "
                + std::to_string(XNOTE_COMPLETE_TAG_ROWS) + ") AND r.deleted = 0");

            statement.bind(1, "{tags} : " + quote(folded) + " *");
            while (statement.step())
                for (const std::string& tag: xnote::search::Extract::tags(statement.text(0), statement.text(1), statement.text(2)))
                    count(counts, tag);
        }
        return ranked(counts, q, limit);
    });
}

std::vector<xnote::search::complete::Item> xnote::search::complete::Complete::people(const std::string_view q, const std::size_t limit) const
{
    sqlite3* db = this->_base.getHandle();
    std::map<std::string, std::pair<std::string, std::size_t>> counts;
    xnote::storage::Statement statement(db, "SELECT v.author, COUNT(DISTINCT v.seq) FROM revisions v JOIN records r ON r.seq = v.seq WHERE v.ai = 0 AND r.deleted = 0 GROUP BY v.author");

    while (statement.step()) {
        const std::string author = statement.text(0);
        const std::string key = xnote::search::Text::fold(author);

        if (key.empty()) continue;
        std::pair<std::string, std::size_t>& slot = counts[key];

        if (slot.first.empty()) slot.first = author;
        slot.second += static_cast<std::size_t>(statement.integer(1));
    }
    return ranked(counts, q, limit);
}

std::vector<xnote::search::complete::Item> xnote::search::complete::Complete::sections(const std::string_view q, const std::size_t limit) const
{
    sqlite3* db = this->_base.getHandle();
    std::map<std::string, std::pair<std::string, std::size_t>> counts;
    xnote::storage::Statement statement(db, "SELECT kind, COUNT(*) FROM records WHERE deleted = 0 AND kind IN (" + allowed_list() + ") GROUP BY kind");

    while (statement.step())
        counts[statement.text(0)] = {statement.text(0), static_cast<std::size_t>(statement.integer(1))};
    return ranked(counts, q, limit);
}

std::vector<xnote::search::complete::Item> xnote::search::complete::Complete::values(const xnote::search::complete::ValueQuery& value, const std::string_view q, const std::size_t limit) const
{
    sqlite3* db = this->_base.getHandle();
    std::map<std::string, std::pair<std::string, std::size_t>> counts;
    std::string path = "$";

    for (const std::string& name: value.path)
        path += ".\"" + name + "\"";
    xnote::storage::Statement statement(db, "SELECT j.type, j.value FROM (SELECT data FROM records WHERE kind = ?1 AND deleted = 0" + std::string(value.table.empty() ? "" : " AND json_extract(data, '$.table') = ?3")
        + " ORDER BY updated DESC LIMIT " + std::to_string(XNOTE_COMPLETE_VALUES) + ") r, json_each(r.data, ?2) j WHERE json_valid(r.data) AND json_type(r.data, ?2) IN ('array', 'text', 'integer', 'real', 'true', 'false')"
        " AND j.type IN ('text', 'integer', 'real', 'true', 'false')");

    statement.bind(1, value.kind);
    statement.bind(2, path);
    if (!value.table.empty()) statement.bind(3, value.table);
    while (statement.step()) {
        const std::string type = statement.text(0);
        const std::string text = type == "true" || type == "false" ? type : statement.text(1);

        if (text.empty() || xnote::search::Text::utf16Length(text) > XNOTE_COMPLETE_TEXT_MAX) continue;
        count(counts, text);
    }
    return ranked(counts, q, limit);
}
