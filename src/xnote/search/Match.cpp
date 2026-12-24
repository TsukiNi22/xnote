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
##  @file Match.cpp

File Description:
##  Tiers exact > prefix > word > substring > fuzzy of one query against fields, as the POC 10a-match.js does them
\**************************************************************/

#define _Attribute
#define _C2DMP
#include <utils/utils.hpp>
#include "xnote/search/Match.hpp"
#include "xnote/search/Text.hpp"
#include <string_view>
#include <algorithm>
#include <optional>
#include <cstddef>
#include <string>
#include <vector>
#include <map>

/* ------------------------------- helpers ------------------------------- */

namespace {

using xnote::search::Prepared;
using xnote::search::Range;
using xnote::search::Score;
using xnote::search::Tier;

Range original(const Prepared& p, const std::size_t start, const std::size_t end)
{
    return {p.map[start], p.mapEnd[end - 1]};
}

std::vector<Range> merge(std::vector<Range> ranges)
{
    std::vector<Range> out;

    std::sort(ranges.begin(), ranges.end(), [](const Range& a, const Range& b) {return a.start != b.start ? a.start < b.start : a.end < b.end;});
    for (const Range& range: ranges) {
        if (!out.empty() && range.start <= out.back().end) out.back().end = std::max(out.back().end, range.end);
        else out.push_back(range);
    }
    return out;
}

Score hit(const Tier tier, const double score, std::vector<Range> ranges)
{
    return {tier, score, merge(std::move(ranges))};
}

double common_share(const std::u32string_view q, const std::u32string_view w)
{
    std::map<char32_t, int> bag;
    std::size_t count = 0;

    for (const char32_t c: w)
        ++bag[c];
    for (const char32_t c: q) {
        auto found = bag.find(c);

        if (found != bag.end() && found->second > 0) {
            --found->second;
            ++count;
        }
    }
    return static_cast<double>(count) / static_cast<double>(q.size());
}

double nearness(const std::u32string_view q, const std::u32string_view w)
{
    const std::string a = xnote::search::Text::toUtf8(q);
    const std::string b = xnote::search::Text::toUtf8(w);
    const double distance = static_cast<double>(utils::algorithms::c2dmp::c2dmp<3>(a, b));

    return (static_cast<double>(q.size()) - distance) / (3.0 * static_cast<double>(q.size()));
}

// The characters of the word that the query has, in order (longest common subsequence), for the highlight
std::vector<Range> subsequence(const std::u32string_view q, const Prepared& p, const xnote::search::Word& word)
{
    const std::u32string_view w = std::u32string_view(p.text).substr(word.s, word.e - word.s);
    std::vector<std::vector<std::size_t>> table(q.size() + 1, std::vector<std::size_t>(w.size() + 1, 0));
    std::vector<Range> out;
    std::size_t i = 0;
    std::size_t j = 0;

    for (std::size_t a = q.size(); a-- > 0;)
        for (std::size_t b = w.size(); b-- > 0;)
            table[a][b] = q[a] == w[b] ? table[a + 1][b + 1] + 1 : std::max(table[a + 1][b], table[a][b + 1]);
    while (i < q.size() && j < w.size()) {
        if (q[i] == w[j] && table[i][j] == table[i + 1][j + 1] + 1) {
            out.push_back(original(p, word.s + j, word.s + j + 1));
            ++i;
            ++j;
        } else if (table[i + 1][j] >= table[i][j + 1]) ++i;
        else ++j;
    }
    return out;
}

std::optional<Score> literal(const std::u32string_view q, const Prepared& p)
{
    std::u32string qc;
    double cov = 0;
    std::size_t at = 0;

    if (q.empty() || p.text.empty()) return std::nullopt;
    cov = std::min(1.0, static_cast<double>(q.size()) / static_cast<double>(p.text.size()));
    for (const char32_t c: q)
        if (c != U' ') qc += c;
    if (p.text == q) return hit(Tier::Exact, 1, {original(p, 0, p.text.size())});
    if (p.compact == qc) return hit(Tier::Exact, 0.98, {original(p, 0, p.text.size())});
    if (p.text.starts_with(q)) return hit(Tier::Prefix, 0.9 + 0.05 * cov, {original(p, 0, q.size())});
    for (std::size_t i = 1; i < p.words.size(); ++i) {
        at = p.words[i].s;
        if (std::u32string_view(p.text).substr(at, q.size()) == q) return hit(Tier::Word, 0.8 + 0.05 * cov, {original(p, at, at + q.size())});
    }
    at = p.text.find(q);
    if (at != std::u32string::npos) return hit(Tier::Substring, 0.62 + 0.05 * cov, {original(p, at, at + q.size())});
    if (qc.size() >= 3) { // glued or split words: "wifi" in "Wi-Fi", "wi fi" in "wifi"
        const std::size_t c = p.compact.find(qc);

        if (c != std::u32string::npos) {
            const std::size_t start = p.cmap[c];
            const std::size_t end = p.cmap[c + qc.size() - 1] + 1;
            const bool first = start == 0 || p.text[start - 1] == U' ';
            const Tier tier = c == 0 ? Tier::Prefix : first ? Tier::Word : Tier::Substring;

            return hit(tier, (c == 0 ? 0.88 : first ? 0.76 : 0.6) + 0.04 * cov, {original(p, start, end)});
        }
    }
    return std::nullopt;
}

std::optional<Score> fuzzy(const std::u32string_view q, const Prepared& p)
{
    const xnote::search::Word* best = nullptr;
    double best_sim = xnote::search::Match::FUZZY_MIN;
    double sim = 0;

    if (q.size() < 3 || q.find(U' ') != std::u32string_view::npos) return std::nullopt;
    if (std::all_of(q.begin(), q.end(), [](const char32_t c) {return c >= U'0' && c <= U'9';})) return std::nullopt; // a number is never "a typo" of another
    for (const xnote::search::Word& word: p.words) {
        const double value = xnote::search::Match::similarity(q, std::u32string_view(p.text).substr(word.s, word.e - word.s));

        if (value >= best_sim) {
            best_sim = value + 1e-9;
            sim = value;
            best = &word;
        }
    }
    if (best == nullptr) return std::nullopt;
    return hit(Tier::Fuzzy, 0.2 + 0.35 * sim, subsequence(q, p, *best));
}

std::optional<Score> part(const std::u32string_view q, const Prepared& p, const bool allow_fuzzy)
{
    std::optional<Score> found = literal(q, p);

    if (found || !allow_fuzzy) return found;
    return fuzzy(q, p);
}

struct Field {
    std::string key;
    double weight;
    Prepared p;
};

struct Part {
    std::string key;
    std::vector<Range> ranges;
};

// What the words of a query found, each one in its best field
struct Words {
    double score = 0; // stays 0 when a word is missing
    Tier weakest = Tier::Exact;
    std::string lead; // field of the best word
    std::vector<std::size_t> typos; // index of the words found only as typos
    std::vector<Part> parts;
};

// The whole query in one field (a phrase)
std::optional<xnote::search::Ranked> best_phrase(const std::u32string_view q, const std::vector<Field>& fields)
{
    std::optional<xnote::search::Ranked> phrase;

    for (const Field& field: fields) {
        const std::optional<Score> m = literal(q, field.p);

        if (m && (!phrase || m->score * field.weight > phrase->score)) {
            phrase = xnote::search::Ranked{m->tier, m->score * field.weight, field.key, {}, {}};
            phrase->ranges[field.key] = m->ranges;
        }
    }
    return phrase;
}

// Every word of the query somewhere
Words every_word(const Prepared& q, const std::vector<Field>& fields, const double threshold, const bool allow_fuzzy)
{
    Words out;
    double lead_score = -1;
    double sum = 0;

    for (std::size_t i = 0; i < q.words.size(); ++i) {
        const std::u32string_view word = std::u32string_view(q.text).substr(q.words[i].s, q.words[i].e - q.words[i].s);
        double best_score = -1;
        Tier best_tier = Tier::Fuzzy;
        std::string best_field;

        for (const Field& field: fields) {
            const std::optional<Score> m = part(word, field.p, allow_fuzzy);

            if (!m || m->score * field.weight < threshold) continue;
            if (m->score * field.weight > best_score) {
                best_score = m->score * field.weight;
                best_tier = m->tier;
                best_field = field.key;
            }
            out.parts.push_back({field.key, m->ranges});
        }
        if (best_score < 0) return out;
        if (best_tier == Tier::Fuzzy) out.typos.push_back(i);
        sum += best_score;
        out.weakest = std::min(out.weakest, best_tier);
        if (best_score > lead_score) {
            lead_score = best_score;
            out.lead = best_field;
        }
    }
    if (!q.words.empty()) out.score = sum / static_cast<double>(q.words.size()) * (q.words.size() > 1 ? 0.97 : 1);
    return out;
}

}

/* ------------------------------- Match ------------------------------- */

double xnote::search::Match::similarity(const std::u32string_view q, const std::u32string_view w)
{
    double best = 0;

    if (q.size() < 3 || q.size() > w.size() + 2) return 0;
    if (w.size() <= q.size() + std::max<std::size_t>(2, q.size() / 3) && common_share(q, w) >= (q.size() == 3 ? 1.0 : COMMON_MIN)) {
        const std::u32string rq(q.rbegin(), q.rend());
        const std::u32string rw(w.rbegin(), w.rend());
        const double ahead = nearness(q, w);
        const double back = nearness(rq, rw);

        best = std::max({ahead, back, (ahead + back) / 2});
    }
    if (q.size() >= 4 && w.size() > q.size() + 1) { // typing in progress: against the start of a longer word
        for (const std::size_t n: {q.size(), q.size() + 1}) {
            const std::u32string_view head = w.substr(0, n);

            if (common_share(q, head) >= COMMON_MIN) best = std::max(best, nearness(q, head) * 0.9);
        }
    }
    return std::min(1.0, best);
}

double xnote::search::Match::weight(const std::string_view field)
{
    static const std::map<std::string_view, double> weights = {
        {"title", 1}, {"label", 1}, {"name", 1}, {"alias", 0.92}, {"tags", 0.85}, {"keywords", 0.85}, {"sub", 0.8}, {"subtitle", 0.8},
        {"heading", 0.75}, {"meta", 0.7}, {"body", 0.62},
    };
    const auto found = weights.find(field);

    return found == weights.end() ? 0.7 : found->second;
}

std::string xnote::search::Match::tierName(const xnote::search::Tier tier)
{
    switch (tier) {
        case xnote::search::Tier::Exact: return "exact";
        case xnote::search::Tier::Prefix: return "prefix";
        case xnote::search::Tier::Word: return "word";
        case xnote::search::Tier::Substring: return "substring";
        case xnote::search::Tier::Fuzzy: return "fuzzy";
    }
    return "fuzzy";
}

std::optional<xnote::search::Ranked> xnote::search::Match::rank(const std::vector<xnote::search::FieldText>& fields, const std::string_view query, const double threshold, const bool allow_fuzzy)
{
    const Prepared q = xnote::search::Text::prepare(query);
    std::vector<Field> prepared;
    xnote::search::Ranked out;
    bool by_phrase = false;

    if (q.text.empty()) return std::nullopt;
    prepared.reserve(fields.size());
    for (const xnote::search::FieldText& field: fields)
        prepared.push_back({field.key, field.weight, xnote::search::Text::prepare(field.text)});
    const std::optional<xnote::search::Ranked> phrase = best_phrase(q.text, prepared);
    Words words = every_word(q, prepared, threshold, allow_fuzzy);

    out.score = std::max(words.score, phrase ? phrase->score : 0);
    if (out.score < threshold) return std::nullopt;
    by_phrase = phrase && phrase->score >= words.score;
    if (by_phrase) out.ranges = phrase->ranges;
    for (const Part& p: words.parts) {
        std::vector<Range>& list = out.ranges[p.key];

        list.insert(list.end(), p.ranges.begin(), p.ranges.end());
        list = merge(list);
    }
    out.tier = by_phrase ? phrase->tier : words.weakest;
    out.field = by_phrase ? phrase->field : words.lead;
    if (!by_phrase) out.fuzzyWords = std::move(words.typos);
    return out;
}

std::optional<xnote::search::Score> xnote::search::Match::match(const std::string_view query, const std::string_view text)
{
    const std::optional<xnote::search::Ranked> ranked = xnote::search::Match::rank({{"text", 1, std::string(text)}}, query);

    if (!ranked) return std::nullopt;
    const auto found = ranked->ranges.find("text");

    return xnote::search::Score{ranked->tier, ranked->score, found == ranked->ranges.end() ? std::vector<Range>{} : found->second};
}
