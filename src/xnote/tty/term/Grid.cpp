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
##  @file Grid.cpp

File Description:
##  Grid of character cells: what a screen draws on, and its ANSI rendering at a color depth
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/term/Grid.hpp"
#include "xnote/tty/term/Text.hpp"
#include <functional>
#include <algorithm>
#include <cstdint>
#include <cstdlib>

// The 16 ANSI colors (xterm values) the 16 color fallback picks from
static constexpr std::uint32_t ANSI16[16] = {
    0x000000, 0xCD0000, 0x00CD00, 0xCDCD00, 0x0000EE, 0xCD00CD, 0x00CDCD, 0xE5E5E5,
    0x7F7F7F, 0xFF0000, 0x00FF00, 0xFFFF00, 0x5C5CFF, 0xFF00FF, 0x00FFFF, 0xFFFFFF,
};

static int channel(const std::uint32_t color, const int shift)
{
    return static_cast<int>((color >> shift) & 0xFFU);
}

static int ansi16(const std::uint32_t color)
{
    int best = 0;
    long bestDistance = -1;

    for (int i = 0; i < 16; i++) {
        const long dr = channel(color, 16) - channel(ANSI16[i], 16);
        const long dg = channel(color, 8) - channel(ANSI16[i], 8);
        const long db = channel(color, 0) - channel(ANSI16[i], 0);
        const long distance = dr * dr + dg * dg + db * db;

        if (bestDistance < 0 || distance < bestDistance) {bestDistance = distance; best = i;}
    }
    return best;
}

static int ansi256(const std::uint32_t color)
{
    const int r = channel(color, 16);
    const int g = channel(color, 8);
    const int b = channel(color, 0);

    if (r == g && g == b) { // the gray ramp 232..255 (or the cube ends)
        if (r < 8) return 16;
        if (r > 248) return 231;
        return 232 + (r - 8) * 24 / 247;
    }
    const std::function<int(int)> level = [](const int v) {return v < 48 ? 0 : (v < 115 ? 1 : (v - 35) / 40);};

    return 16 + 36 * level(r) + 6 * level(g) + level(b);
}

static std::string color_code(const std::uint32_t color, const bool background, const xnote::tty::Depth depth)
{
    if (color == xnote::tty::COLOR_DEFAULT || depth == xnote::tty::Depth::None) return "";
    if (depth == xnote::tty::Depth::TrueColor)
        return std::string(background ? ";48;2;" : ";38;2;") + std::to_string(channel(color, 16)) + ";" + std::to_string(channel(color, 8)) + ";" + std::to_string(channel(color, 0));
    if (depth == xnote::tty::Depth::Ansi256) return std::string(background ? ";48;5;" : ";38;5;") + std::to_string(ansi256(color));
    const int index = ansi16(color);
    const int base = index < 8 ? (background ? 40 : 30) : (background ? 100 : 90);

    return ";" + std::to_string(base + (index & 7));
}

std::string xnote::tty::sgr(const xnote::tty::Attr& attr, const xnote::tty::Depth depth)
{
    std::string out = "0";

    if (attr.flags & xnote::tty::ATTR_BOLD) out += ";1";
    if (attr.flags & xnote::tty::ATTR_DIM) out += ";2";
    if (attr.flags & xnote::tty::ATTR_ITALIC) out += ";3";
    if (attr.flags & xnote::tty::ATTR_UNDER) out += ";4";
    if (attr.flags & xnote::tty::ATTR_REVERSE) out += ";7";
    out += color_code(attr.fg, false, depth);
    out += color_code(attr.bg, true, depth);
    return out;
}

void xnote::tty::Grid::resize(const int cols, const int rows)
{
    this->_cols = std::max(cols, 0);
    this->_rows = std::max(rows, 0);
    this->_cells.assign(static_cast<std::size_t>(this->_cols) * static_cast<std::size_t>(this->_rows), xnote::tty::Cell{});
}

void xnote::tty::Grid::clear(const xnote::tty::Attr& attr)
{
    std::fill(this->_cells.begin(), this->_cells.end(), xnote::tty::Cell{U' ', attr});
}

const xnote::tty::Cell& xnote::tty::Grid::at(const int x, const int y) const
{
    static const xnote::tty::Cell blank;

    if (x < 0 || y < 0 || x >= this->_cols || y >= this->_rows) return blank;
    return this->_cells[static_cast<std::size_t>(y) * static_cast<std::size_t>(this->_cols) + static_cast<std::size_t>(x)];
}

void xnote::tty::Grid::put(const int x, const int y, const char32_t ch, const xnote::tty::Attr& attr)
{
    const int w = xnote::tty::text::width(ch);

    if (x < 0 || y < 0 || x >= this->_cols || y >= this->_rows || w == 0) return;
    const std::size_t index = static_cast<std::size_t>(y) * static_cast<std::size_t>(this->_cols) + static_cast<std::size_t>(x);

    if (w == 2 && x + 1 >= this->_cols) {this->_cells[index] = {U' ', attr}; return;}
    this->_cells[index] = {ch, attr};
    if (w == 2) this->_cells[index + 1] = {0, attr};
}

int xnote::tty::Grid::text(const int x, const int y, const std::string_view utf8, const xnote::tty::Attr& attr, const int maxCells)
{
    std::size_t pos = 0;
    int cx = x;
    const int limit = maxCells < 0 ? this->_cols : std::min(this->_cols, x + maxCells);

    while (pos < utf8.size()) {
        const char32_t ch = xnote::tty::text::decode(utf8, pos);
        const int w = xnote::tty::text::width(ch);

        if (w == 0) continue;
        if (cx + w > limit) break;
        this->put(cx, y, ch, attr);
        cx += w;
    }
    return cx;
}

void xnote::tty::Grid::fill(const int x, const int y, const int w, const int h, const xnote::tty::Attr& attr, const char32_t ch)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) this->put(x + i, y + j, ch, attr);
}

void xnote::tty::Grid::hline(const int x, const int y, const int w, const char32_t ch, const xnote::tty::Attr& attr)
{
    for (int i = 0; i < w; i++) this->put(x + i, y, ch, attr);
}

void xnote::tty::Grid::recolor(const int x, const int y, const int w, const xnote::tty::Attr& attr)
{
    for (int i = 0; i < w; i++) {
        if (x + i < 0 || y < 0 || x + i >= this->_cols || y >= this->_rows) continue;
        this->_cells[static_cast<std::size_t>(y) * static_cast<std::size_t>(this->_cols) + static_cast<std::size_t>(x + i)].attr = attr;
    }
}

std::string xnote::tty::Grid::line(const int y) const
{
    std::string out;

    for (int x = 0; x < this->_cols; x++) {
        const char32_t ch = this->at(x, y).ch;

        if (ch != 0) xnote::tty::text::encode(ch, out);
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

std::string xnote::tty::Grid::plain(void) const
{
    std::string out;

    for (int y = 0; y < this->_rows; y++) {
        if (y > 0) out += '\n';
        out += this->line(y);
    }
    return out;
}

std::vector<std::string> xnote::tty::Grid::render(const xnote::tty::Depth depth) const
{
    std::vector<std::string> rows;

    for (int y = 0; y < this->_rows; y++) {
        std::string out;
        std::string current;
        bool first = true;

        for (int x = 0; x < this->_cols; x++) {
            const xnote::tty::Cell& cell = this->at(x, y);

            if (cell.ch == 0) continue; // second half of a wide character
            const std::string code = xnote::tty::sgr(cell.attr, depth);

            if (first || code != current) {
                out += "\x1b[" + code + "m";
                current = code;
                first = false;
            }
            xnote::tty::text::encode(cell.ch, out);
        }
        out += "\x1b[0m";
        rows.push_back(std::move(out));
    }
    return rows;
}
