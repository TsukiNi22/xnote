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
##  @file Text.cpp

File Description:
##  Fold, tokens, phonetic key and Damerau-Levenshtein of the search
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/search/Text.hpp"
#include <string_view>
#include <algorithm>
#include <cstddef>
#include <vector>
#include <string>
#include <regex>

/* ------------------------------- fold ------------------------------- */

namespace {

// Latin-1 letters from U+00C0: the base letters ('!' = separator, '1' = "ae", '2' = "ss", '3' = "th")
constexpr std::string_view LATIN1 = "aaaaaa1ceeeeiiiidnooooo!ouuuuy32aaaaaa1ceeeeiiiidnooooo!ouuuuy3y";
// Latin Extended-A from U+0100 ('4' = "ij", '5' = "oe")
constexpr std::string_view LATIN_A = "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiii44jjkkkllllllllllnnnnnnnnnoooooo55rrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
static_assert(LATIN1.size() == 64 && LATIN_A.size() == 128, "one letter per code point");

void append_base(const char base, std::u32string& out)
{
    switch (base) {
        case '1': out += U"ae"; break;
        case '2': out += U"ss"; break;
        case '3': out += U"th"; break;
        case '4': out += U"ij"; break;
        case '5': out += U"oe"; break;
        default: out += static_cast<char32_t>(base); break;
    }
}

bool is_separator(const char32_t c)
{
    return (c >= 0x2000 && c <= 0x2BFF) || (c >= 0x2E00 && c <= 0x2E7F) || (c >= 0x3000 && c <= 0x303F) || (c >= 0xFE00 && c <= 0xFE6F)
        || (c >= 0xFF00 && c <= 0xFF0F) || (c >= 0xFF1A && c <= 0xFF20) || (c >= 0xFF3B && c <= 0xFF40) || (c >= 0xFF5B && c <= 0xFF65)
        || (c >= 0xFFF0 && c <= 0xFFFF) || (c >= 0x1F000 && c <= 0x1FAFF) || (c >= 0xE0000 && c <= 0xE007F) || c == 0x00D7 || c == 0x00F7;
}

// The folded form of one code point in `out`; false = a separator; an empty `out` with true = dropped (a combining mark)
bool fold_char(const char32_t c, std::u32string& out)
{
    out.clear();
    if (c < 0x80) {
        if (c >= 'A' && c <= 'Z') out += static_cast<char32_t>(c + 32);
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += c;
        else return false;
        return true;
    }
    if (c < 0xC0) {
        if (c == 0xAA) out += U'a';
        else if (c == 0xBA) out += U'o';
        else if (c == 0xB5) out += char32_t(0x3BC);
        else if (c == 0xB2 || c == 0xB3) out += static_cast<char32_t>(U'0' + (c - 0xB0));
        else if (c == 0xB9) out += U'1';
        else return false;
        return true;
    }
    if (c < 0x100) {
        const char base = LATIN1[c - 0xC0];

        if (base == '!') return false;
        append_base(base, out);
        return true;
    }
    if (c < 0x180) {
        append_base(LATIN_A[c - 0x100], out);
        return true;
    }
    if (c >= 0x300 && c <= 0x36F) return true; // combining mark: dropped
    if (c >= 0x391 && c <= 0x3A9 && c != 0x3A2) out += static_cast<char32_t>(c + 0x20);
    else if (c == 0x386 || c == 0x3AC) out += char32_t(0x3B1);
    else if (c == 0x388 || c == 0x3AD) out += char32_t(0x3B5);
    else if (c == 0x389 || c == 0x3AE) out += char32_t(0x3B7);
    else if (c == 0x38A || c == 0x3AF || c == 0x3CA || c == 0x390) out += char32_t(0x3B9);
    else if (c == 0x38C || c == 0x3CC) out += char32_t(0x3BF);
    else if (c == 0x38E || c == 0x3CD || c == 0x3CB || c == 0x3B0) out += char32_t(0x3C5);
    else if (c == 0x38F || c == 0x3CE) out += char32_t(0x3C9);
    else if (c == 0x401 || c == 0x451) out += char32_t(0x435);
    else if (c >= 0x400 && c <= 0x40F) out += static_cast<char32_t>(c + 0x50);
    else if (c >= 0x410 && c <= 0x42F) out += static_cast<char32_t>(c + 0x20);
    else if (c >= 0x1E00 && c <= 0x1EFF) out += static_cast<char32_t>(c | 1); // Latin Extended Additional: the lower case of each pair
    else if (c >= 0xFF21 && c <= 0xFF3A) out += static_cast<char32_t>(U'a' + (c - 0xFF21));
    else if (c >= 0xFF41 && c <= 0xFF5A) out += static_cast<char32_t>(U'a' + (c - 0xFF41));
    else if (c >= 0xFF10 && c <= 0xFF19) out += static_cast<char32_t>(U'0' + (c - 0xFF10));
    else if (is_separator(c)) return false;
    else out += c;
    return true;
}

// Next code point of UTF-8 text at `at` (moved past it); an invalid sequence gives U+FFFD (a separator)
char32_t next_char(const std::string_view text, std::size_t& at)
{
    const unsigned char lead = static_cast<unsigned char>(text[at]);
    std::size_t size = 1;
    char32_t c = 0xFFFD;

    if (lead < 0x80) {
        ++at;
        return lead;
    }
    if (lead >= 0xC2 && lead <= 0xDF) {
        size = 2;
        c = lead & 0x1F;
    } else if (lead >= 0xE0 && lead <= 0xEF) {
        size = 3;
        c = lead & 0x0F;
    } else if (lead >= 0xF0 && lead <= 0xF4) {
        size = 4;
        c = lead & 0x07;
    } else {
        ++at;
        return 0xFFFD;
    }
    if (at + size > text.size()) {
        ++at;
        return 0xFFFD;
    }
    for (std::size_t i = 1; i < size; ++i) {
        const unsigned char byte = static_cast<unsigned char>(text[at + i]);

        if ((byte & 0xC0) != 0x80) {
            ++at;
            return 0xFFFD;
        }
        c = (c << 6) | (byte & 0x3F);
    }
    if ((size == 3 && (c < 0x800 || (c >= 0xD800 && c <= 0xDFFF))) || (size == 4 && (c < 0x10000 || c > 0x10FFFF))) {
        ++at;
        return 0xFFFD;
    }
    at += size;
    return c;
}

}

/* ------------------------------- Text ------------------------------- */

xnote::search::Prepared xnote::search::Text::prepare(const std::string_view text)
{
    xnote::search::Prepared out;
    std::u32string folded;
    std::size_t at = 0;
    std::size_t unit = 0;
    bool gap = false;

    while (at < text.size()) {
        const char32_t c = next_char(text, at);
        const std::size_t width = c > 0xFFFF ? 2 : 1;

        if (!fold_char(c, folded)) {
            gap = !out.text.empty();
            unit += width;
            continue;
        }
        if (folded.empty() && !gap && !out.mapEnd.empty()) out.mapEnd.back() = unit + width; // a combining mark stays with its letter
        if (!folded.empty() && gap) {
            out.text += U' ';
            out.map.push_back(unit);
            out.mapEnd.push_back(unit);
            gap = false;
        }
        for (const char32_t f: folded) {
            out.text += f;
            out.map.push_back(unit);
            out.mapEnd.push_back(unit + width);
        }
        unit += width;
    }
    for (std::size_t i = 0; i < out.text.size();) {
        std::size_t end = i;

        while (end < out.text.size() && out.text[end] != U' ')
            ++end;
        out.words.push_back({i, end});
        i = end + 1;
    }
    for (std::size_t i = 0; i < out.text.size(); ++i) {
        if (out.text[i] == U' ') continue;
        out.compact += out.text[i];
        out.cmap.push_back(i);
    }
    return out;
}

std::vector<std::string> xnote::search::Text::tokens(const std::string_view text)
{
    const xnote::search::Prepared prepared = xnote::search::Text::prepare(text);
    std::vector<std::string> out;

    out.reserve(prepared.words.size());
    for (const xnote::search::Word& word: prepared.words)
        if (word.e - word.s <= XNOTE_SEARCH_TOKEN_MAX) out.push_back(xnote::search::Text::toUtf8(std::u32string_view(prepared.text).substr(word.s, word.e - word.s)));
    return out;
}

std::string xnote::search::Text::fold(const std::string_view text)
{
    std::string out;

    for (const std::string& token: xnote::search::Text::tokens(text)) {
        if (!out.empty()) out += ' ';
        out += token;
    }
    return out;
}

std::string xnote::search::Text::phonetic(const std::string_view word)
{
    struct Rule {
        std::regex pattern;
        const char* to;
    };
    static const std::vector<Rule> rules = [] {
        const std::vector<std::pair<const char*, const char*>> source = {
            {"^h", ""}, {"ph", "f"}, {"th", "t"}, {"[cs]h", "S"}, {"h", ""},
            {"gu(?=[eiy])", "g"}, {"g(?=[eiy])", "j"}, {"gn", "n"},
            {"qu?", "k"}, {"c(?=[eiy])", "s"}, {"c", "k"},
            {"x", "ks"}, {"w", "v"}, {"z", "s"}, {"y", "i"},
            {"eau|au", "o"}, {"ou", "u"}, {"oi", "wa"}, {"ai|ei|ay", "e"},
            {"oeu|eu", "2"},
            {"(ain|ein|in|im|un|um)(?![aeiouhnm])", "I"}, {"(an|am|en|em)(?![aeiouhnm])", "A"}, {"(on|om)(?![aeiouhnm])", "O"},
            {"(er|ez)$", "e"},
            {"([aeiouAIO2])s(?=[aeiouAIO2])", "$1z"},
            {"(.)\\1+", "$1"},
        };
        std::vector<Rule> out;

        for (const auto &[from, to]: source)
            out.push_back({std::regex(from, std::regex::ECMAScript | std::regex::optimize), to});
        return out;
    }();
    static const std::regex tail("[stdxpe]+$", std::regex::ECMAScript | std::regex::optimize);
    std::string w;

    for (const char c: word)
        if (c >= 'a' && c <= 'z') w += c;
    if (w.size() < 2) return w;
    for (const Rule& rule: rules)
        w = std::regex_replace(w, rule.pattern, rule.to);
    if (w.size() > 2) w = std::regex_replace(w, tail, "");
    return w;
}

std::size_t xnote::search::Text::damerau(const std::u32string_view a, const std::u32string_view b, const std::size_t max) // xstyle: ignore LU-DISTANCE (not a distance between two points of a vector type)
{
    const std::size_t la = a.size();
    const std::size_t lb = b.size();
    std::vector<std::size_t> before(lb + 1, 0);
    std::vector<std::size_t> previous(lb + 1, 0);
    std::vector<std::size_t> current(lb + 1, 0);

    if ((la > lb ? la - lb : lb - la) > max) return max + 1;
    for (std::size_t j = 0; j <= lb; ++j)
        previous[j] = j;
    for (std::size_t i = 1; i <= la; ++i) {
        std::size_t best = i;

        current[0] = i;
        for (std::size_t j = 1; j <= lb; ++j) {
            const std::size_t cost = a[i - 1] == b[j - 1] ? 0 : 1;
            std::size_t value = std::min({previous[j] + 1, current[j - 1] + 1, previous[j - 1] + cost});

            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) value = std::min(value, before[j - 2] + 1);
            current[j] = value;
            best = std::min(best, value);
        }
        if (best > max) return max + 1;
        std::swap(before, previous);
        std::swap(previous, current);
    }
    return previous[lb];
}

std::u32string xnote::search::Text::toU32(const std::string_view text)
{
    std::u32string out;
    std::size_t at = 0;

    while (at < text.size())
        out += next_char(text, at);
    return out;
}

std::string xnote::search::Text::toUtf8(const std::u32string_view text)
{
    std::string out;

    for (const char32_t c: text) {
        if (c < 0x80) out += static_cast<char>(c);
        else if (c < 0x800) {
            out += static_cast<char>(0xC0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            out += static_cast<char>(0xE0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (c >> 18));
            out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    return out;
}

std::size_t xnote::search::Text::utf16Length(const std::string_view text)
{
    std::size_t at = 0;
    std::size_t units = 0;

    while (at < text.size())
        units += next_char(text, at) > 0xFFFF ? 2 : 1;
    return units;
}

std::size_t xnote::search::Text::length(const std::string_view text)
{
    std::size_t at = 0;
    std::size_t count = 0;

    while (at < text.size()) {
        (void)next_char(text, at);
        ++count;
    }
    return count;
}
