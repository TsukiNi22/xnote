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
##  @file Text.cpp

File Description:
##  UTF-8 helpers of the terminal UI: decode, encode, cell width, fit and wrap
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/term/Text.hpp"
#include <functional>

static constexpr char32_t REPLACEMENT = 0xFFFD;

char32_t xnote::tty::text::decode(const std::string_view text, std::size_t& pos)
{
    const unsigned char byte = static_cast<unsigned char>(text[pos]);
    std::size_t extra = 0;
    char32_t ch = 0;
    char32_t min = 0;

    if (byte < 0x80) {pos++; return byte;}
    if (byte >= 0xC2 && byte <= 0xDF) {extra = 1; ch = byte & 0x1FU; min = 0x80;}
    else if (byte >= 0xE0 && byte <= 0xEF) {extra = 2; ch = byte & 0x0FU; min = 0x800;}
    else if (byte >= 0xF0 && byte <= 0xF4) {extra = 3; ch = byte & 0x07U; min = 0x10000;}
    else {pos++; return REPLACEMENT;}
    if (pos + extra >= text.size()) {pos++; return REPLACEMENT;} // cut sequence
    for (std::size_t i = 1; i <= extra; i++) {
        const unsigned char next = static_cast<unsigned char>(text[pos + i]);

        if ((next & 0xC0U) != 0x80U) {pos++; return REPLACEMENT;}
        ch = (ch << 6) | (next & 0x3FU);
    }
    if (ch < min || ch > 0x10FFFF || (ch >= 0xD800 && ch <= 0xDFFF)) {pos++; return REPLACEMENT;}
    pos += extra + 1;
    return ch;
}

void xnote::tty::text::encode(const char32_t value, std::string& out)
{
    char32_t ch = value;

    if (ch > 0x10FFFF || (ch >= 0xD800 && ch <= 0xDFFF)) ch = REPLACEMENT;
    if (ch < 0x80) out.push_back(static_cast<char>(ch));
    else if (ch < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (ch >> 6)));
        out.push_back(static_cast<char>(0x80 | (ch & 0x3F)));
    } else if (ch < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (ch >> 12)));
        out.push_back(static_cast<char>(0x80 | ((ch >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (ch & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (ch >> 18)));
        out.push_back(static_cast<char>(0x80 | ((ch >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((ch >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (ch & 0x3F)));
    }
}

int xnote::tty::text::width(const char32_t ch)
{
    if (ch == U'\t') return 1; // drawn as one space, the text keeps the tab
    if (ch == 0 || ch < 0x20 || (ch >= 0x7F && ch < 0xA0)) return 0;
    if ((ch >= 0x0300 && ch <= 0x036F) || (ch >= 0x200B && ch <= 0x200F) || (ch >= 0xFE00 && ch <= 0xFE0F) || (ch >= 0x20D0 && ch <= 0x20FF)) return 0;
    if ((ch >= 0x1100 && ch <= 0x115F) || (ch >= 0x2E80 && ch <= 0xA4CF) || (ch >= 0xAC00 && ch <= 0xD7A3) || (ch >= 0xF900 && ch <= 0xFAFF)
        || (ch >= 0xFE30 && ch <= 0xFE6F) || (ch >= 0xFF00 && ch <= 0xFF60) || (ch >= 0xFFE0 && ch <= 0xFFE6) || (ch >= 0x1F300 && ch <= 0x1F64F)
        || (ch >= 0x1F900 && ch <= 0x1F9FF) || (ch >= 0x20000 && ch <= 0x3FFFD)) return 2;
    return 1;
}

std::u32string xnote::tty::text::decode_all(const std::string_view text)
{
    std::u32string out;
    std::size_t pos = 0;

    while (pos < text.size()) out.push_back(xnote::tty::text::decode(text, pos));
    return out;
}

std::string xnote::tty::text::encode_all(const std::u32string_view text)
{
    std::string out;

    for (const char32_t ch: text) xnote::tty::text::encode(ch, out);
    return out;
}

int xnote::tty::text::cells(const std::string_view text)
{
    int total = 0;
    std::size_t pos = 0;

    while (pos < text.size()) total += xnote::tty::text::width(xnote::tty::text::decode(text, pos));
    return total;
}

std::string xnote::tty::text::fit(const std::string_view text, const int max)
{
    std::string out;
    std::size_t pos = 0;
    int used = 0;

    if (max <= 0) return out;
    if (xnote::tty::text::cells(text) <= max) return std::string(text);
    while (pos < text.size()) {
        const char32_t ch = xnote::tty::text::decode(text, pos);
        const int w = xnote::tty::text::width(ch);

        if (used + w > max - 1) break;
        xnote::tty::text::encode(ch, out);
        used += w;
    }
    out += "\xE2\x80\xA6"; // …
    return out;
}

std::string xnote::tty::text::pad(const std::string_view text, const int max, const bool right)
{
    const std::string cut = xnote::tty::text::fit(text, max);
    const int fill = max - xnote::tty::text::cells(cut);
    const std::string spaces(static_cast<std::size_t>(fill > 0 ? fill : 0), ' ');

    return right ? spaces + cut : cut + spaces;
}

std::vector<std::string> xnote::tty::text::wrap(const std::string_view text, const int max)
{
    std::vector<std::string> lines;
    std::string line;
    std::string word;
    int lineCells = 0;
    int wordCells = 0;
    std::size_t pos = 0;
    const int limit = max < 1 ? 1 : max;

    const std::function<void(void)> flushLine = [&]() {lines.push_back(line); line.clear(); lineCells = 0;};
    const std::function<void(void)> flushWord = [&]() {
        if (word.empty()) return;
        if (lineCells > 0 && lineCells + 1 + wordCells > limit) flushLine();
        if (lineCells > 0) {line += ' '; lineCells++;}
        line += word;
        lineCells += wordCells;
        word.clear();
        wordCells = 0;
    };

    while (pos < text.size()) {
        const char32_t ch = xnote::tty::text::decode(text, pos);

        if (ch == U'\n') {flushWord(); flushLine();}
        else if (ch == U' ' || ch == U'\t' || ch == U'\r') flushWord();
        else {
            const int w = xnote::tty::text::width(ch);

            if (wordCells + w > limit) { // a word longer than a line: cut
                flushWord();
                if (lineCells > 0) flushLine();
            }
            xnote::tty::text::encode(ch, word);
            wordCells += w;
        }
    }
    flushWord();
    if (!line.empty() || lines.empty()) flushLine();
    return lines;
}
