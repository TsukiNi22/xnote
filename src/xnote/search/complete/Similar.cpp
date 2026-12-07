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
##  @file Similar.cpp

File Description:
##  Related records of a record and the section suggested for a new text, on the terms of the search index
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/search/complete/Similar.hpp"
#include "xnote/search/SearchType.hpp"
#include "xnote/search/Extract.hpp"
#include "xnote/search/Index.hpp"
#include "xnote/search/Text.hpp"
#include "xnote/storage/Sql.hpp"
#include <unordered_map>
#include <unordered_set>
#include <string_view>
#include <functional>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <cmath>
#include <map>

#define XNOTE_RELATED_ROWS 200   // index rows read by related
#define XNOTE_CLASSIFY_ROWS 50   // neighbours that vote
#define XNOTE_RELATED_SHARED 3   // tags in common that count as all
#define XNOTE_CLASSIFY_TAGS 5

/* ------------------------------- helpers ------------------------------- */

namespace {

// BM25 weights of the six fields (5.A): title, alias, tags, heading, meta, body
constexpr double WEIGHTS[XNOTE_SEARCH_FIELDS] = {3, 2.5, 2, 1.5, 1.5, 1};
const char* PARENT = "CASE WHEN r.kind = 'rows' THEN (SELECT t.data FROM records t WHERE t.kind = 'tables' AND t.id = json_extract(r.data, '$.table') AND t.deleted = 0) END";

struct Weighted {
    std::string term;
    double weight = 0;
};

struct Neighbour {
    std::int64_t seq = 0;
    double bm25 = 0; // lower is better
};

struct Row {
    std::string kind;
    std::string id;
    std::string data;
    std::string parent;
    std::uint64_t rev = 0;
    std::int64_t updated = 0;
};

std::string quote(const std::string_view text)
{
    std::string out = "\"";

    for (const char c: text)
        out += c == '"' ? std::string("\"\"") : std::string(1, c);
    return out + "\"";
}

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

// tf of the tokens of some texts, each one weighted; `rows` counts the texts holding each token (the rows of the source)
void add_terms(std::unordered_map<std::string, double>& tf, std::unordered_map<std::string, std::size_t>& rows, const std::string& text, const double weight, std::unordered_set<std::string>& seen)
{
    for (const std::string& token: xnote::search::Text::tokens(text)) {
        if (xnote::search::Text::utf16Length(token) <= 2) continue;
        tf[token] += weight;
        if (seen.insert(token).second) ++rows[token];
    }
}

// The best terms by tf x log(1 + N / df); a term that no other row holds is left out; `known` = terms found in the base
std::vector<Weighted> best_terms(sqlite3* db, const std::unordered_map<std::string, double>& tf, const std::unordered_map<std::string, std::size_t>& rows, std::size_t* known)
{
    std::vector<Weighted> out;
    xnote::storage::Statement total(db, "SELECT COUNT(*) FROM search_rows");
    xnote::storage::Statement lookup(db, "SELECT df FROM search_terms WHERE term = ?1");
    const double n = total.step() ? static_cast<double>(total.integer(0)) : 0;

    for (const auto &[term, weight]: tf) {
        lookup.reset();
        lookup.bind(1, term);
        if (!lookup.step()) continue;
        const std::int64_t df = lookup.integer(0);
        const auto self = rows.find(term);

        if (known != nullptr && df > 0) ++*known;
        if (df <= static_cast<std::int64_t>(self == rows.end() ? 0 : self->second)) continue;
        out.push_back({term, weight * std::log(1 + n / static_cast<double>(df))});
    }
    std::sort(out.begin(), out.end(), [](const Weighted& a, const Weighted& b) {return a.weight != b.weight ? a.weight > b.weight : a.term < b.term;});
    if (out.size() > XNOTE_RELATED_TERMS) out.resize(XNOTE_RELATED_TERMS);
    return out;
}

// The live records matching one of the terms, best BM25 first, `skip` left out
std::vector<Neighbour> neighbours(sqlite3* db, const std::vector<Weighted>& terms, const std::int64_t skip, const std::size_t rows)
{
    std::vector<Neighbour> out;
    std::unordered_map<std::int64_t, std::size_t> at;
    std::string match;

    for (const Weighted& term: terms)
        match += (match.empty() ? "" : " OR ") + quote(term.term);
    if (match.empty()) return out;
    xnote::storage::Statement statement(db, "SELECT sr.seq, CAST(bm25(search, 3, 2.5, 2, 1.5, 1.5, 1) * 1000000 AS INTEGER) AS b FROM search JOIN search_rows sr ON sr.row = search.rowid JOIN records r ON r.seq = sr.seq"
        " WHERE search MATCH ?1 AND r.deleted = 0 AND sr.seq != ?2 ORDER BY b LIMIT " + std::to_string(rows));

    statement.bind(1, match);
    statement.bind(2, skip);
    while (statement.step()) {
        const std::int64_t seq = statement.integer(0);
        const double bm25 = static_cast<double>(statement.integer(1)) / 1000000.0;
        const auto found = at.find(seq);

        if (found == at.end()) {
            at[seq] = out.size();
            out.push_back({seq, bm25});
        } else out[found->second].bm25 = std::min(out[found->second].bm25, bm25);
    }
    return out;
}

Row read_row(xnote::storage::Statement& statement)
{
    Row row;

    row.kind = statement.text(0);
    row.id = statement.text(1);
    row.data = statement.text(2);
    row.parent = statement.text(3);
    row.rev = static_cast<std::uint64_t>(statement.integer(4));
    row.updated = statement.integer(5);
    return row;
}

std::vector<std::string> folded_tags(const Row& row)
{
    std::vector<std::string> out;

    for (const std::string& tag: xnote::search::Extract::tags(row.kind, row.data, row.parent))
        out.push_back(xnote::search::Text::fold(tag));
    return out;
}

}

/* ------------------------------- related ------------------------------- */

xnote::search::complete::RelatedList xnote::search::complete::Similar::related(const std::string& kind, const std::string& id, const std::string& lang, const std::size_t limit) const
{
    sqlite3* db = this->_base.getHandle();

    return guarded([&]() {
        xnote::search::complete::RelatedList out;
        xnote::storage::Statement source(db, std::string("SELECT r.kind, r.id, r.data, ") + PARENT + ", r.rev, r.updated, r.seq FROM records r WHERE r.kind = ?1 AND r.id = ?2 AND r.deleted = 0");
        std::unordered_map<std::string, double> tf;
        std::unordered_map<std::string, std::size_t> rows;

        if (!this->_base.isReadOnly()) (void)xnote::search::Index::flush(db);
        source.bind(1, kind);
        source.bind(2, id);
        if (!source.step()) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound);
        const Row self = read_row(source);
        const std::int64_t seq = source.integer(6);
        std::vector<std::string> mine = folded_tags(self);

        for (const xnote::search::Doc& doc: xnote::search::Extract::rows(self.kind, self.id, self.data, self.parent)) {
            std::unordered_set<std::string> seen;

            for (std::size_t field = 0; field < XNOTE_SEARCH_FIELDS; ++field)
                add_terms(tf, rows, doc.fields[field], WEIGHTS[field], seen);
        }
        const std::vector<Weighted> terms = best_terms(db, tf, rows, nullptr);

        for (const Weighted& term: terms)
            out.terms.push_back(term.term);
        std::vector<Neighbour> found = neighbours(db, terms, seq, XNOTE_RELATED_ROWS);

        if (found.empty()) return out;
        const double best = found.front().bm25 < 0 ? found.front().bm25 : -1;

        if (found.size() > limit * 4) found.resize(limit * 4); // the tags are read for the best ones only
        xnote::storage::Statement fetch(db, std::string("SELECT r.kind, r.id, r.data, ") + PARENT + ", r.rev, r.updated FROM records r WHERE r.seq = ?1");

        for (const Neighbour& neighbour: found) {
            fetch.reset();
            fetch.bind(1, neighbour.seq);
            if (!fetch.step()) continue;
            const Row row = read_row(fetch);
            const std::vector<xnote::search::Doc> docs = xnote::search::Extract::rows(row.kind, row.id, row.data, row.parent);
            std::unordered_set<std::string> tokens;
            xnote::search::complete::Related related;
            std::size_t shared = 0;

            for (const std::string& tag: folded_tags(row))
                shared += std::find(mine.begin(), mine.end(), tag) != mine.end() ? 1 : 0;
            related.kind = row.kind;
            related.id = row.id;
            related.rev = row.rev;
            related.updated = row.updated;
            related.tags = xnote::search::Extract::tags(row.kind, row.data, row.parent);
            for (const xnote::search::Doc& doc: docs) {
                if (related.title.empty() || doc.lang == lang) related.title = doc.fields[0];
                for (const std::string& field: doc.fields)
                    for (const std::string& token: xnote::search::Text::tokens(field))
                        tokens.insert(token);
            }
            for (const std::string& term: out.terms)
                if (tokens.contains(term)) related.shared.push_back(term);
            related.score = 0.75 * std::clamp(neighbour.bm25 / best, 0.0, 1.0) + 0.25 * static_cast<double>(std::min<std::size_t>(shared, XNOTE_RELATED_SHARED)) / XNOTE_RELATED_SHARED;
            out.results.push_back(std::move(related));
        }
        std::stable_sort(out.results.begin(), out.results.end(), [](const xnote::search::complete::Related& a, const xnote::search::complete::Related& b) {return a.score > b.score;});
        if (out.results.size() > limit) out.results.resize(limit);
        return out;
    });
}

/* ------------------------------- classify ------------------------------- */

xnote::search::complete::Classified xnote::search::complete::Similar::classify(const std::string_view title, const std::string_view text) const
{
    sqlite3* db = this->_base.getHandle();

    return guarded([&]() {
        xnote::search::complete::Classified out;
        std::unordered_map<std::string, double> tf;
        std::unordered_map<std::string, std::size_t> rows;
        std::unordered_set<std::string> seen;
        std::map<std::string, double> sections;
        std::map<std::string, std::pair<std::string, double>> tags;
        double total = 0;

        if (!this->_base.isReadOnly()) (void)xnote::search::Index::flush(db);
        add_terms(tf, rows, std::string(title), 3, seen);
        add_terms(tf, rows, std::string(text), 1, seen);
        rows.clear(); // a new text is not in the base: every known term counts
        const std::vector<Weighted> terms = best_terms(db, tf, rows, &out.known);
        const std::vector<Neighbour> found = neighbours(db, terms, -1, XNOTE_CLASSIFY_ROWS);

        if (found.empty()) return out;
        const double best = found.front().bm25 < 0 ? found.front().bm25 : -1;
        xnote::storage::Statement fetch(db, std::string("SELECT r.kind, r.id, r.data, ") + PARENT + ", r.rev, r.updated FROM records r WHERE r.seq = ?1");

        for (const Neighbour& neighbour: found) {
            fetch.reset();
            fetch.bind(1, neighbour.seq);
            if (!fetch.step()) continue;
            const Row row = read_row(fetch);
            const double vote = std::clamp(neighbour.bm25 / best, 0.0, 1.0);

            sections[row.kind] += vote;
            total += vote;
            for (const std::string& tag: xnote::search::Extract::tags(row.kind, row.data, row.parent)) {
                std::pair<std::string, double>& slot = tags[xnote::search::Text::fold(tag)];

                if (slot.first.empty()) slot.first = tag;
                slot.second += vote;
            }
        }
        if (total <= 0) return out;
        for (const auto &[kind, vote]: sections)
            out.sections.push_back({kind, vote / total});
        for (const auto &[key, value]: tags)
            if (!key.empty()) out.tags.push_back({value.first, value.second / total});
        const std::function<bool(const xnote::search::complete::Vote&, const xnote::search::complete::Vote&)> order = [](const xnote::search::complete::Vote& a, const xnote::search::complete::Vote& b) {return a.score != b.score ? a.score > b.score : a.name < b.name;};

        std::stable_sort(out.sections.begin(), out.sections.end(), order);
        std::stable_sort(out.tags.begin(), out.tags.end(), order);
        if (out.tags.size() > XNOTE_CLASSIFY_TAGS) out.tags.resize(XNOTE_CLASSIFY_TAGS);
        out.section = out.sections.front().name;
        out.confidence = out.sections.front().score;
        return out;
    });
}
