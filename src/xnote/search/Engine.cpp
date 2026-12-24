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
##  @file Engine.cpp

File Description:
##  Expansion of the words through the vocabulary, FTS5 passes, tiers and threshold, order, highlights, facets
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/search/Extract.hpp"
#include "xnote/search/Engine.hpp"
#include "xnote/search/Index.hpp"
#include "xnote/search/Match.hpp"
#include "xnote/search/Text.hpp"
#include "xnote/storage/Sql.hpp"
#include "xnote/search/Fts.hpp"
#include <unordered_set>
#include <string_view>
#include <type_traits>
#include <functional>
#include <sqlite3.h>
#include <algorithm>
#include <optional>
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <cmath>
#include <map>
#include <set>

/* ------------------------------- helpers ------------------------------- */

namespace {

using xnote::search::Parsed;
using xnote::search::Result;
using xnote::search::Term;
using xnote::search::Tier;

#define XNOTE_SEARCH_EXACT_MAX 400 // up to this many matches, every one is scored (exact total and facets)
#define XNOTE_SEARCH_EXTRA 200 // candidates fetched beyond the page in each pass
#define XNOTE_SEARCH_FALLBACK 200 // candidates of the OR fallback
#define XNOTE_SEARCH_SNIPPET 130 // UTF-16 units of a snippet
#define XNOTE_SEARCH_SHORT 160 // a field up to this length is returned whole

constexpr double FIELD_WEIGHTS[XNOTE_SEARCH_FIELDS] = {1, 0.92, 0.85, 0.75, 0.7, 0.62};

// Candidates of one word, all taken from the vocabulary
struct Expansion {
    std::string word;
    bool known = false; // the word is a term
    std::vector<std::string> prefixes; // terms starting with it, by df (for the suggestion and the completion)
    std::vector<std::string> substrings;
    std::vector<std::string> glued; // two parts or none
    std::vector<std::string> joined; // with the word before or after
    std::vector<std::string> typos; // nearest first
    std::vector<std::string> sounds; // same phonetic key
};

struct Candidate {
    std::int64_t seq = 0;
    double bm25 = 0;
};

bool digits_only(const std::string& word)
{
    return std::all_of(word.begin(), word.end(), [](const char c) {return c >= '0' && c <= '9';});
}

std::string upper_bound(const std::string& prefix)
{
    return prefix + "\xff";
}

std::int64_t df_of(sqlite3* db, const std::string& term)
{
    xnote::storage::Statement statement(db, "SELECT df FROM search_terms WHERE term = ?1");

    statement.bind(1, term);
    return statement.step() ? statement.integer(0) : 0;
}

std::vector<Term> prefix_terms(sqlite3* db, const std::string& prefix, const std::size_t limit, const bool with_itself)
{
    xnote::storage::Statement statement(db, std::string("SELECT term, df FROM search_terms WHERE term ") + (with_itself ? ">=" : ">") + " ?1 AND term < ?2 ORDER BY df DESC, term LIMIT ?3");
    std::vector<Term> out;

    statement.bind(1, prefix);
    statement.bind(2, upper_bound(prefix));
    statement.bind(3, static_cast<std::int64_t>(limit));
    while (statement.step())
        out.push_back({statement.text(0), static_cast<std::size_t>(statement.integer(1))});
    return out;
}

// Substrings, through the trigrams of the vocabulary
void add_substrings(sqlite3* db, const std::string& word, Expansion& out)
{
    xnote::storage::Statement statement(db, "SELECT t.term FROM search_grams g JOIN search_terms t ON t.id = g.rowid WHERE search_grams MATCH ?1 ORDER BY t.df DESC LIMIT 40");

    statement.bind(1, xnote::search::fts::quote(word));
    while (statement.step() && out.substrings.size() < 32) {
        const std::string term = statement.text(0);

        if (!term.starts_with(word)) out.substrings.push_back(term);
    }
}

// Typos: trigram candidates, kept by the c2dmp similarity of the POC (w: the word in UTF-32)
void add_typos(sqlite3* db, const std::string& word, const std::u32string& w, Expansion& out)
{
    std::string grams;
    std::vector<std::pair<std::size_t, Term>> near;

    for (std::size_t i = 0; i + 3 <= w.size(); ++i)
        grams += (grams.empty() ? "" : " OR ") + xnote::search::fts::quote(xnote::search::Text::toUtf8(std::u32string_view(w).substr(i, 3)));
    xnote::storage::Statement statement(db, "SELECT t.term, t.df FROM (SELECT rowid AS id, rank AS r FROM search_grams WHERE search_grams MATCH ?1 ORDER BY rank LIMIT 200) g JOIN search_terms t ON t.id = g.id");

    statement.bind(1, grams);
    while (statement.step()) {
        const std::string term = statement.text(0);
        const std::u32string candidate = xnote::search::Text::toU32(term);

        if (term == word || xnote::search::Match::similarity(w, candidate) < xnote::search::Match::FUZZY_MIN) continue;
        near.push_back({xnote::search::Text::damerau(w, candidate, 3), {term, static_cast<std::size_t>(statement.integer(1))}}); // xstyle: ignore LU-DISTANCE (not a distance between two points of a vector type)
    }
    std::sort(near.begin(), near.end(), [](const std::pair<std::size_t, Term>& a, const std::pair<std::size_t, Term>& b) {return a.first != b.first ? a.first < b.first : a.second.df != b.second.df ? a.second.df > b.second.df : a.second.term < b.second.term;});
    for (std::size_t i = 0; i < near.size() && i < 8; ++i)
        out.typos.push_back(near[i].second.term);
}

void add_sounds(sqlite3* db, const std::string& word, Expansion& out)
{
    const std::string key = xnote::search::Text::phonetic(word);

    if (key.size() < 2) return;
    xnote::storage::Statement sounds(db, "SELECT term FROM search_terms WHERE phon = ?1 AND term <> ?2 ORDER BY df DESC, term LIMIT 6");

    sounds.bind(1, key);
    sounds.bind(2, word);
    while (sounds.step())
        out.sounds.push_back(sounds.text(0));
}

// Glued words: the best split in two terms
void add_glued(sqlite3* db, const std::u32string& w, Expansion& out)
{
    double best = -1;

    for (std::size_t k = 2; k + 2 <= w.size(); ++k) {
        const std::string left = xnote::search::Text::toUtf8(std::u32string_view(w).substr(0, k));
        const std::string right = xnote::search::Text::toUtf8(std::u32string_view(w).substr(k));
        const std::int64_t dl = df_of(db, left);
        const std::int64_t dr = dl > 0 ? df_of(db, right) : 0;

        if (dl > 0 && dr > 0) {
            const double score = static_cast<double>(std::min(k, w.size() - k)) + std::log(1.0 + static_cast<double>(dl + dr));

            if (score > best) {
                best = score;
                out.glued = {left, right};
            }
        }
    }
}

Expansion expand(sqlite3* db, const std::string& word)
{
    Expansion out;
    const std::u32string w = xnote::search::Text::toU32(word);

    out.word = word;
    out.known = df_of(db, word) > 0;
    for (const Term& term: prefix_terms(db, word, 24, false))
        out.prefixes.push_back(term.term);
    if (w.size() >= 3) add_substrings(db, word, out);
    if (w.size() >= 3 && !digits_only(word)) {
        add_typos(db, word, w, out);
        add_sounds(db, word, out);
    }
    if (!out.known && w.size() >= 5) add_glued(db, w, out);
    return out;
}

std::vector<Expansion> expand_all(sqlite3* db, const Parsed& parsed)
{
    std::vector<Expansion> out;

    for (const std::string& word: parsed.words)
        out.push_back(expand(db, word));
    for (std::size_t i = 0; i + 1 < out.size(); ++i) { // "wi fi" -> wifi
        const std::string join = out[i].word + out[i + 1].word;

        if (df_of(db, join) > 0) {
            out[i].joined.push_back(join);
            out[i + 1].joined.push_back(join);
        }
    }
    return out;
}

// One FTS5 group: the OR of the candidates of a word for a pass (2 = word and prefixes, 3 = + substrings and glued, 4 = + typos)
std::string group(const Expansion& e, const int pass)
{
    std::vector<std::string> parts = {xnote::search::fts::quote(e.word) + "*"};

    if (pass >= 3) {
        for (const std::string& term: e.substrings)
            parts.push_back(xnote::search::fts::quote(term));
        for (const std::string& term: e.joined)
            parts.push_back(xnote::search::fts::quote(term));
        if (e.glued.size() == 2) parts.push_back("(" + xnote::search::fts::quote(e.glued[0]) + " AND " + xnote::search::fts::quote(e.glued[1]) + ")");
    }
    if (pass >= 4) {
        for (const std::string& term: e.typos)
            parts.push_back(xnote::search::fts::quote(term));
        for (const std::string& term: e.sounds)
            parts.push_back(xnote::search::fts::quote(term));
    }
    if (parts.size() == 1) return parts[0];
    std::string out = "(";
    for (std::size_t i = 0; i < parts.size(); ++i)
        out += (i == 0 ? "" : " OR ") + parts[i];
    return out + ")";
}

std::string tag_filter(const Parsed& parsed)
{
    std::string out;

    for (const std::string& tag: parsed.tags) {
        const std::vector<std::string> tokens = xnote::search::Text::tokens(tag);
        std::string phrase;

        for (const std::string& token: tokens)
            phrase += (phrase.empty() ? "" : " ") + token;
        if (!phrase.empty()) out += (out.empty() ? "" : " AND ") + std::string("tags : ") + xnote::search::fts::quote(phrase);
    }
    return out;
}

// The MATCH expression of a pass (1 = title / alias start, 2..4 = group() with the words ANDed), tags ANDed
std::string expression(const std::vector<Expansion>& expansions, const Parsed& parsed, const int pass, const std::string& joiner = " AND ")
{
    std::string words;
    const std::string tags = tag_filter(parsed);

    if (pass == 1) {
        std::string phrase;

        for (const Expansion& e: expansions)
            phrase += (phrase.empty() ? "" : " ") + e.word;
        if (!phrase.empty()) words = "{title alias} : ^ " + xnote::search::fts::quote(phrase) + (parsed.partial ? " *" : "");
    } else {
        for (const Expansion& e: expansions)
            words += (words.empty() ? "" : joiner) + group(e, pass);
        if (joiner != " AND " && !words.empty()) words = "(" + words + ")";
    }
    if (words.empty()) return tags;
    return tags.empty() ? words : words + " AND " + tags;
}

std::string kinds_clause(const std::vector<std::string>& kinds)
{
    std::string out;

    for (std::size_t i = 0; i < kinds.size(); ++i)
        out += (i == 0 ? " AND r.kind IN (?" : ", ?") + std::to_string(i + 2);
    return out.empty() ? out : out + ")";
}

void bind_kinds(xnote::storage::Statement& statement, const std::vector<std::string>& kinds)
{
    for (std::size_t i = 0; i < kinds.size(); ++i)
        statement.bind(static_cast<int>(i + 2), kinds[i]);
}

// The records matched by an expression, each with its best row (BM25 with the language bonus), best first
std::vector<Candidate> candidates(sqlite3* db, const std::string& match, const std::vector<std::string>& kinds, const std::string& lang, const std::size_t limit)
{
    std::vector<Candidate> out;
    std::unordered_set<std::int64_t> seen;
    xnote::storage::Statement statement(db, "SELECT sr.seq, sr.lang, CAST(bm25(search, 3, 2.5, 2, 1.5, 1.5, 1) * 1000000 AS INTEGER) AS b FROM search JOIN search_rows sr ON sr.row = search.rowid"
        " JOIN records r ON r.seq = sr.seq WHERE search MATCH ?1 AND r.deleted = 0" + kinds_clause(kinds) + " ORDER BY b LIMIT " + std::to_string(limit));

    if (match.empty()) return out;
    statement.bind(1, match);
    bind_kinds(statement, kinds);
    while (statement.step()) {
        const std::int64_t seq = statement.integer(0);
        const double bm25 = static_cast<double>(statement.integer(2)) / 1000000.0 * (statement.text(1) == lang ? 1.25 : 1.0);

        if (seen.insert(seq).second) out.push_back({seq, bm25});
        else
            for (Candidate& candidate: out)
                if (candidate.seq == seq) candidate.bm25 = std::min(candidate.bm25, bm25);
    }
    std::stable_sort(out.begin(), out.end(), [](const Candidate& a, const Candidate& b) {return a.bm25 < b.bm25;});
    return out;
}

// Records matched by an expression, per kind (no kinds filter), counted up to XNOTE_SEARCH_COUNT_MAX + 1
std::map<std::string, std::size_t> count(sqlite3* db, const std::string& match)
{
    std::map<std::string, std::size_t> out;
    xnote::storage::Statement statement(db, "SELECT r.kind, count(*) FROM (SELECT DISTINCT sr.seq AS seq FROM search JOIN search_rows sr ON sr.row = search.rowid WHERE search MATCH ?1 LIMIT "
        + std::to_string(XNOTE_SEARCH_COUNT_MAX + 1) + ") m JOIN records r ON r.seq = m.seq WHERE r.deleted = 0 GROUP BY r.kind");

    if (match.empty()) return out;
    statement.bind(1, match);
    while (statement.step())
        out[statement.text(0)] = static_cast<std::size_t>(statement.integer(1));
    return out;
}

// UTF-16 offset -> byte offset of a UTF-8 text (one entry per UTF-16 unit + the end)
std::vector<std::size_t> utf16_offsets(const std::string& text)
{
    std::vector<std::size_t> out;
    std::size_t at = 0;

    while (at < text.size()) {
        const unsigned char lead = static_cast<unsigned char>(text[at]);
        const std::size_t size = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;

        out.push_back(at);
        if (size == 4) out.push_back(at); // the second unit of a surrogate pair: never a cut point
        at = std::min(text.size(), at + size);
    }
    out.push_back(text.size());
    return out;
}

xnote::search::Hit make_hit(const std::string& field, const std::string& text, const std::vector<xnote::search::Range>& ranges, const bool whole)
{
    xnote::search::Hit hit;
    const std::vector<std::size_t> offsets = utf16_offsets(text);
    const std::size_t length = offsets.size() - 1;
    std::size_t start = 0;
    std::size_t end = length;

    hit.field = field;
    if (whole || length <= XNOTE_SEARCH_SHORT || ranges.empty()) {
        hit.text = text;
        hit.ranges = ranges;
        return hit;
    }
    start = ranges[0].start > 40 ? ranges[0].start - 40 : 0;
    end = std::min(length, start + XNOTE_SEARCH_SNIPPET);
    if (ranges[0].end > end) end = std::min(length, ranges[0].end + 20);
    while (start > 0 && offsets[start] == offsets[start - 1]) // never inside a surrogate pair
        --start;
    while (end < length && offsets[end] == offsets[end - 1])
        ++end;
    hit.text = text.substr(offsets[start], offsets[end] - offsets[start]);
    hit.cutBefore = start > 0;
    hit.cutAfter = end < length;
    for (const xnote::search::Range& range: ranges) {
        if (range.end <= start || range.start >= end) continue;
        hit.ranges.push_back({std::max(range.start, start) - start, std::min(range.end, end) - start});
    }
    return hit;
}

bool better(const Result& a, const Result& b)
{
    if (a.tier != b.tier) return a.tier > b.tier;
    if (a.bm25 != b.bm25) return a.bm25 < b.bm25;
    if (a.updated != b.updated) return a.updated > b.updated;
    return a.seq < b.seq;
}

// Reads the records of the candidates and ranks them with Match
class Scorer {
    private:
        xnote::storage::Statement _read;
        const Parsed& _parsed;
        std::string _lang;
        std::string _alternate; // the query with its unknown words replaced from the vocabulary (phonetic keys the matcher does not see)

    public:
        Scorer(sqlite3* db, const Parsed& parsed, const std::string& lang): _read(db, "SELECT kind, id, data, rev, updated, deleted, CASE WHEN kind = 'rows' THEN (SELECT t.data FROM records t WHERE t.kind = 'tables'"
            " AND t.id = json_extract(r.data, '$.table') AND t.deleted = 0) END FROM records r WHERE seq = ?1"), _parsed{parsed}, _lang{lang} { /* Nothing */ };

        void setAlternate(const std::string& alternate) {this->_alternate = alternate;};

        // The result of a candidate, nullopt under the threshold or without the tags of the query; `query` = "" uses the parsed words
        std::optional<Result> score(const Candidate& candidate, const bool fuzzy, const std::string& query_text = "")
        {
            const std::string& query = query_text.empty() ? this->_parsed.text : query_text;
            Result out;
            std::string data;
            std::string parent;
            std::optional<xnote::search::Ranked> best;
            const xnote::search::Doc* shown = nullptr;
            std::vector<xnote::search::Doc> docs;

            this->_read.reset();
            this->_read.bind(1, candidate.seq);
            if (!this->_read.step() || this->_read.integer(5) != 0) return std::nullopt;
            out.kind = this->_read.text(0);
            out.id = this->_read.text(1);
            data = this->_read.text(2);
            out.rev = static_cast<std::uint64_t>(this->_read.integer(3));
            out.updated = this->_read.integer(4);
            parent = this->_read.text(6);
            out.seq = candidate.seq;
            out.bm25 = candidate.bm25;
            out.tags = xnote::search::Extract::tags(out.kind, data, parent);
            if (!this->_parsed.tags.empty()) {
                std::set<std::string> have;

                for (const std::string& tag: out.tags)
                    have.insert(xnote::search::Text::fold(tag));
                for (const std::string& tag: this->_parsed.tags)
                    if (!have.contains(tag)) return std::nullopt;
            }
            docs = xnote::search::Extract::rows(out.kind, out.id, data, parent);
            if (docs.empty()) return std::nullopt;
            for (const xnote::search::Doc& doc: docs) {
                std::vector<xnote::search::FieldText> fields;
                std::optional<xnote::search::Ranked> ranked;

                for (std::size_t field = 0; field < XNOTE_SEARCH_FIELDS; ++field)
                    fields.push_back({xnote::search::Extract::fieldName(field), FIELD_WEIGHTS[field], doc.fields[field]});
                if (query.empty()) ranked = xnote::search::Ranked{Tier::Exact, 1, "title", {}, {}}; // tags only
                else ranked = xnote::search::Match::rank(fields, query, xnote::search::Match::THRESHOLD, fuzzy);
                if (!ranked) continue;
                const bool lang_first = doc.lang == this->_lang && shown != nullptr && shown->lang != this->_lang;
                if (!best || ranked->tier > best->tier || (ranked->tier == best->tier && (ranked->score > best->score + 1e-9 || (lang_first && ranked->score >= best->score - 0.05)))) {
                    best = ranked;
                    shown = &doc;
                }
            }
            if (!best && fuzzy && query_text.empty() && !this->_alternate.empty() && this->_alternate != query) {
                std::optional<Result> again = this->score(candidate, fuzzy, this->_alternate);

                if (again) again->tier = Tier::Fuzzy;
                return again;
            }
            if (!best) return std::nullopt;
            out.tier = best->tier;
            out.score = std::round(best->score * 1000) / 1000;
            out.lang = shown->lang;
            const std::function<std::vector<xnote::search::Range>(const std::string&)> ranges_of = [&](const std::string& field) {
                const std::map<std::string, std::vector<xnote::search::Range>>::const_iterator found = best->ranges.find(field);

                return found == best->ranges.end() ? std::vector<xnote::search::Range>{} : found->second;
            };
            out.title = make_hit("title", shown->fields[0], ranges_of("title"), true);
            for (std::size_t field = 1; field < XNOTE_SEARCH_FIELDS && out.highlights.size() < 2; ++field) {
                const std::string name = xnote::search::Extract::fieldName(field);
                const std::vector<xnote::search::Range> ranges = ranges_of(name);

                if (!ranges.empty() && !shown->fields[field].empty()) out.highlights.push_back(make_hit(name, shown->fields[field], ranges, false));
            }
            return out;
        };
};

std::vector<xnote::search::TagCount> tag_facets(const std::vector<Result>& results)
{
    std::map<std::string, std::pair<std::string, std::size_t>> counts; // folded -> (as written, count)
    std::vector<xnote::search::TagCount> out;

    for (std::size_t i = 0; i < results.size() && i < XNOTE_SEARCH_PAGES_MAX; ++i) {
        std::set<std::string> once;

        for (const std::string& tag: results[i].tags) {
            const std::string key = xnote::search::Text::fold(tag);

            if (key.empty() || !once.insert(key).second) continue;
            std::pair<std::string, std::size_t>& slot = counts[key];

            if (slot.first.empty()) slot.first = tag;
            ++slot.second;
        }
    }
    for (const auto &[key, value]: counts)
        out.push_back({value.first, value.second});
    std::stable_sort(out.begin(), out.end(), [](const xnote::search::TagCount& a, const xnote::search::TagCount& b) {return a.count != b.count ? a.count > b.count : a.tag < b.tag;});
    if (out.size() > 20) out.resize(20);
    return out;
}

std::string suggestion_of(const std::vector<Expansion>& expansions, const Parsed& parsed, bool& changed)
{
    std::string out;

    changed = false;
    for (std::size_t i = 0; i < expansions.size(); ++i) {
        const Expansion& e = expansions[i];
        const bool last = i + 1 == expansions.size() && parsed.partial;
        std::string word = e.word;

        if (!e.known && !(last && !e.prefixes.empty()) && e.joined.empty()) {
            if (!e.typos.empty()) word = e.typos[0];
            else if (!e.sounds.empty()) word = e.sounds[0];
            else if (e.glued.size() == 2) word = e.glued[0] + " " + e.glued[1];
        }
        changed = changed || word != e.word;
        out += (out.empty() ? "" : " ") + word;
    }
    return out;
}

bool is_kind_name(const std::string& kind)
{
    bool valid = !kind.empty() && kind.size() <= 32;

    for (const char c: kind)
        valid = valid && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_');
    return valid;
}

xnote::search::Status light_status(sqlite3* db, const bool read_only)
{
    xnote::search::Status out;

    if (xnote::search::Index::building(db)) return xnote::search::Index::status(db, read_only);
    xnote::storage::Statement version(db, "SELECT coalesce((SELECT value FROM meta WHERE key = 'search'), 0)");
    out.version = version.step() ? static_cast<int>(version.integer(0)) : 0;
    if (out.version < XNOTE_SEARCH_RULES) out.state = "stale";
    else if (read_only && xnote::search::Index::queued(db) > 0) {
        out.state = "stale";
        out.pending = xnote::search::Index::queued(db);
    }
    return out;
}

bool wanted(const std::vector<std::string>& kinds, const std::string& kind)
{
    return kinds.empty() || std::find(kinds.begin(), kinds.end(), kind) != kinds.end();
}

// Few matches: every one is scored, so the total and the facets are exact
void score_every(sqlite3* db, Scorer& scorer, const std::string& match, const std::vector<std::string>& kinds, xnote::search::Results& out, std::vector<Result>& all)
{
    for (const Candidate& candidate: candidates(db, match, {}, out.lang, XNOTE_SEARCH_EXACT_MAX * XNOTE_SEARCH_SLOTS)) {
        std::optional<Result> result = scorer.score(candidate, true);

        if (!result) continue;
        ++out.facets.kinds[result->kind];
        if (wanted(kinds, result->kind)) all.push_back(std::move(*result));
    }
}

// Many matches: passes, strongest first, until the page is full; the total and the facets come from the counts
void score_passes(sqlite3* db, Scorer& scorer, const std::vector<Expansion>& expansions, const Parsed& parsed, const xnote::search::Query& query, const std::vector<std::string>& kinds, const std::map<std::string, std::size_t>& counts, xnote::search::Results& out, std::vector<Result>& all)
{
    const std::size_t need = query.group ? XNOTE_SEARCH_PAGES_MAX : std::min<std::size_t>(query.offset + query.limit + 1, XNOTE_SEARCH_PAGES_MAX + 1);
    std::unordered_set<std::int64_t> seen;

    out.facets.kinds = counts;
    for (int pass = 1; pass <= 4 && all.size() < need; ++pass) {
        for (const Candidate& candidate: candidates(db, expression(expansions, parsed, pass), kinds, out.lang, (need + XNOTE_SEARCH_EXTRA) * 2)) {
            if (!seen.insert(candidate.seq).second) continue;
            std::optional<Result> result = scorer.score(candidate, pass == 4);

            if (result) all.push_back(std::move(*result));
        }
    }
    for (const auto &[kind, n]: counts)
        if (wanted(kinds, kind)) out.total += n;
}

// OR fallback: the records holding most of the words
void or_fallback(sqlite3* db, Scorer& scorer, const std::vector<Expansion>& expansions, const Parsed& parsed, const std::vector<std::string>& kinds, xnote::search::Results& out, std::vector<Result>& all)
{
    std::vector<std::pair<std::size_t, Result>> some;

    for (const Candidate& candidate: candidates(db, expression(expansions, parsed, 3, " OR "), kinds, out.lang, XNOTE_SEARCH_FALLBACK * 4)) {
        std::string words;
        std::size_t found = 0;

        for (const std::string& word: parsed.words) {
            if (!scorer.score(candidate, true, word)) continue;
            words += (words.empty() ? "" : " ") + word;
            ++found;
        }
        if (found == 0) continue;
        std::optional<Result> result = scorer.score(candidate, true, words);
        if (result) some.push_back({found, std::move(*result)});
        if (some.size() >= XNOTE_SEARCH_FALLBACK) break;
    }
    std::stable_sort(some.begin(), some.end(), [](const std::pair<std::size_t, Result>& a, const std::pair<std::size_t, Result>& b) {return a.first != b.first ? a.first > b.first : better(a.second, b.second);});
    for (std::pair<std::size_t, Result>& item: some)
        all.push_back(std::move(item.second));
    out.orFallback = !all.empty();
    if (out.orFallback) {
        out.facets.kinds.clear();
        for (const Result& result: all)
            ++out.facets.kinds[result.kind];
    }
}

// The ordered results moved into the groups or into the page of the query
void fill_results(const xnote::search::Query& query, const bool exact, std::vector<Result>& all, xnote::search::Results& out)
{
    if (query.group) {
        std::map<std::string, std::size_t> index;

        for (Result& result: all) {
            if (!index.contains(result.kind)) {
                index[result.kind] = out.groups.size();
                out.groups.push_back({result.kind, exact ? 0 : out.facets.kinds[result.kind], {}});
            }
            xnote::search::Group& slot = out.groups[index[result.kind]];

            if (exact) ++slot.count;
            if (slot.results.size() < query.perGroup) slot.results.push_back(std::move(result));
        }
        return;
    }
    const std::size_t end = std::min({all.size(), query.offset + query.limit, static_cast<std::size_t>(XNOTE_SEARCH_PAGES_MAX)});

    for (std::size_t i = query.offset; i < end; ++i)
        out.results.push_back(std::move(all[i]));
    out.more = end < all.size() && end < XNOTE_SEARCH_PAGES_MAX;
}

}

/* ------------------------------- parse ------------------------------- */

xnote::search::Parsed xnote::search::Engine::parse(const std::string_view text)
{
    xnote::search::Parsed out;
    std::size_t from = 0;
    std::size_t to = text.size();
    bool last_is_word = false;

    while (from < to && (text[from] == ' ' || text[from] == '\t' || text[from] == '\n' || text[from] == '\r'))
        ++from;
    while (to > from && (text[to - 1] == ' ' || text[to - 1] == '\t' || text[to - 1] == '\n' || text[to - 1] == '\r'))
        --to;
    const std::string_view q = text.substr(from, to - from);
    if (q.size() > XNOTE_SEARCH_QUERY_MAX) throw utils::exception::ErrorException(utils::exception::ExternalCode::SearchInvalidQuery, "q: over 256 bytes");
    for (const char c: q)
        if ((static_cast<unsigned char>(c) < 0x20 && c != ' ' && c != '\t') || c == 0x7F)
            throw utils::exception::ErrorException(utils::exception::ExternalCode::SearchInvalidQuery, "q: control character");
    for (std::size_t at = 0; at < q.size();) {
        std::size_t end = at;

        while (end < q.size() && q[end] != ' ' && q[end] != '\t')
            ++end;
        const std::string_view part = q.substr(at, end - at);

        last_is_word = false;
        if (part.size() > 1 && part[0] == '#') {
            const std::string tag = xnote::search::Text::fold(part.substr(1));

            if (!tag.empty() && std::find(out.tags.begin(), out.tags.end(), tag) == out.tags.end()) out.tags.push_back(tag);
        } else if (part.starts_with("in:") || part.starts_with("section:")) {
            const std::string kind(part.substr(part.find(':') + 1));

            if (is_kind_name(kind) && std::find(out.kinds.begin(), out.kinds.end(), kind) == out.kinds.end()) out.kinds.push_back(kind);
        } else if (!part.empty()) {
            for (std::string& token: xnote::search::Text::tokens(part))
                out.words.push_back(std::move(token));
            last_is_word = true;
        }
        at = end;
        while (at < q.size() && (q[at] == ' ' || q[at] == '\t'))
            ++at;
    }
    if (out.words.size() > XNOTE_SEARCH_WORDS_MAX) throw utils::exception::ErrorException(utils::exception::ExternalCode::SearchInvalidQuery, "q: over 16 words");
    if (out.tags.size() > XNOTE_SEARCH_TAGS_MAX) throw utils::exception::ErrorException(utils::exception::ExternalCode::SearchInvalidQuery, "q: over 8 tags");
    out.partial = last_is_word && to == text.size();
    for (const std::string& word: out.words)
        out.text += (out.text.empty() ? "" : " ") + word;
    return out;
}

/* ------------------------------- search ------------------------------- */

xnote::search::Results xnote::search::Engine::search(const xnote::search::Query& query) const
{
    sqlite3* db = this->_base.getHandle();
    const bool read_only = this->_base.isReadOnly();

    return xnote::search::fts::guarded([&]() {
        xnote::search::Results out;
        const xnote::search::Parsed parsed = xnote::search::Engine::parse(query.text);
        std::vector<std::string> kinds = query.kinds;
        std::vector<Result> all;
        bool exact = false;

        if (!read_only) (void)xnote::search::Index::flush(db);
        for (const std::string& kind: parsed.kinds)
            if (std::find(kinds.begin(), kinds.end(), kind) == kinds.end()) kinds.push_back(kind);
        out.words = parsed.words;
        out.tags = parsed.tags;
        out.kinds = kinds;
        out.lang = query.lang.empty() ? "en" : query.lang;
        out.partial = parsed.partial;
        out.index = light_status(db, read_only);
        if (parsed.words.empty() && parsed.tags.empty()) return out;
        const std::vector<Expansion> expansions = expand_all(db, parsed);
        const std::map<std::string, std::size_t> counts = count(db, expression(expansions, parsed, 4));
        std::size_t matched = 0;
        Scorer scorer(db, parsed, out.lang);
        bool changed = false;
        const std::string fix = suggestion_of(expansions, parsed, changed);

        if (changed) scorer.setAlternate(fix);
        for (const auto &[kind, n]: counts)
            matched += n;
        exact = matched <= XNOTE_SEARCH_EXACT_MAX;
        if (exact) score_every(db, scorer, expression(expansions, parsed, 4), kinds, out, all);
        else {
            score_passes(db, scorer, expansions, parsed, query, kinds, counts, out, all);
            out.approx = matched > XNOTE_SEARCH_COUNT_MAX;
        }
        if (all.empty() && parsed.words.size() >= 2) {
            or_fallback(db, scorer, expansions, parsed, kinds, out, all);
            exact = exact || out.orFallback;
        } else std::stable_sort(all.begin(), all.end(), better);
        if (exact) out.total = all.size();
        out.facets.tags = tag_facets(all);
        fill_results(query, exact, all, out);
        out.hasSuggestion = changed;
        if (changed) out.suggestion = fix;
        if (parsed.partial && !expansions.empty() && !expansions.back().prefixes.empty()) out.completion = expansions.back().prefixes[0].substr(expansions.back().word.size());
        return out;
    });
}

/* ------------------------------- completion ------------------------------- */

std::vector<xnote::search::Term> xnote::search::Engine::terms(const std::string_view prefix, const std::size_t limit) const
{
    const std::vector<std::string> tokens = xnote::search::Text::tokens(prefix);

    if (tokens.empty()) return {};
    return xnote::search::fts::guarded([&]() {
        if (!this->_base.isReadOnly()) (void)xnote::search::Index::flush(this->_base.getHandle());
        return prefix_terms(this->_base.getHandle(), tokens.back(), limit, true);
    });
}

std::vector<xnote::search::Result> xnote::search::Engine::titles(const std::string_view prefix, const std::vector<std::string>& kinds, const std::size_t limit) const
{
    sqlite3* db = this->_base.getHandle();
    xnote::search::Parsed parsed = xnote::search::Engine::parse(prefix);

    parsed.tags.clear();
    if (parsed.words.empty()) return {};
    return xnote::search::fts::guarded([&]() {
        std::vector<Result> out;
        std::unordered_set<std::int64_t> seen;
        std::string phrase;
        std::string words;
        Scorer scorer(db, parsed, "");

        if (!this->_base.isReadOnly()) (void)xnote::search::Index::flush(db);
        for (const std::string& word: parsed.words) {
            phrase += (phrase.empty() ? "" : " ") + word;
            words += (words.empty() ? "" : " AND ") + xnote::search::fts::quote(word) + "*";
        }
        for (const std::string& match: {"{title alias} : ^ " + xnote::search::fts::quote(phrase) + " *", "{title alias} : (" + words + ")"}) {
            for (const Candidate& candidate: candidates(db, match, kinds, "", limit + XNOTE_SEARCH_EXTRA)) {
                if (!seen.insert(candidate.seq).second) continue;
                std::optional<Result> result = scorer.score(candidate, false);

                if (result && result->title.ranges.size() > 0) out.push_back(std::move(*result));
            }
            if (out.size() >= limit) break;
        }
        std::stable_sort(out.begin(), out.end(), better);
        if (out.size() > limit) out.resize(limit);
        return out;
    });
}

std::vector<xnote::search::TagCount> xnote::search::Engine::tags(const std::string_view prefix, const std::size_t limit) const
{
    sqlite3* db = this->_base.getHandle();
    const std::string folded = xnote::search::Text::fold(prefix);

    return xnote::search::fts::guarded([&]() {
        std::map<std::string, std::pair<std::string, std::size_t>> counts;
        std::vector<xnote::search::TagCount> out;
        std::string kinds;
        std::vector<std::string> allowed = xnote::search::Extract::kinds();

        for (const std::string& kind: allowed)
            kinds += (kinds.empty() ? "'" : ", '") + kind + "'";
        xnote::storage::Statement statement(db, "SELECT j.value FROM records r, json_each(r.data, '$.tags') j WHERE r.deleted = 0 AND r.kind IN (" + kinds + ") AND json_valid(r.data) AND j.type = 'text'");
        while (statement.step()) {
            const std::string tag = statement.text(0);
            const std::string key = xnote::search::Text::fold(tag);

            if (key.empty() || !key.starts_with(folded)) continue;
            std::pair<std::string, std::size_t>& slot = counts[key];

            if (slot.first.empty()) slot.first = tag;
            ++slot.second;
        }
        for (const auto &[key, value]: counts)
            out.push_back({value.first, value.second});
        std::stable_sort(out.begin(), out.end(), [](const xnote::search::TagCount& a, const xnote::search::TagCount& b) {return a.count != b.count ? a.count > b.count : a.tag < b.tag;});
        if (out.size() > limit) out.resize(limit);
        return out;
    });
}

std::string xnote::search::Engine::suggest(const std::string_view query) const
{
    sqlite3* db = this->_base.getHandle();
    const xnote::search::Parsed parsed = xnote::search::Engine::parse(query);

    return xnote::search::fts::guarded([&]() {
        bool changed = false;
        const std::string fix = suggestion_of(expand_all(db, parsed), parsed, changed);

        return changed ? fix : std::string();
    });
}
