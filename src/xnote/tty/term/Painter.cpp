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
##  @file Painter.cpp

File Description:
##  The 5 TTY styles: the palette and how each one draws the title, a panel, a row, a message and the key hints
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/term/Painter.hpp"
#include "xnote/tty/term/Text.hpp"
#include <x/design/colors.hpp>
#include <functional>
#include <algorithm>

using xnote::tty::Style;
using xnote::tty::Tone;

static constexpr char32_t ROUND[] = {U'╭', U'╮', U'╰', U'╯', U'─', U'│'};
static constexpr char32_t DOUBLE[] = {U'╔', U'╗', U'╚', U'╝', U'═', U'║'};
static constexpr char32_t ARROW = U''; // powerline segment arrow

static constexpr xnote::tty::Palette PHOSPHOR = {0x050a07, 0x3ddc97, 0x2ea876, 0x1c6b4a, 0x1c6b4a, 0x07130d, 0x0c1f15, 0x0a1a11, 0x9bffc8, 0x0f3322, 0x050a07, 0xf0a742, 0xf2625f, 0x3ddc97, 0x7fe8c0};

// The colors of xsuite (libx design tokens); a light terminal has its page as surface and the sidebar as head
static xnote::tty::Palette xsuite_palette(const x::design::Scheme scheme)
{
    using x::design::Color;
    const std::function<std::uint32_t(const x::design::Rgb)> pack = [](const x::design::Rgb rgb) {
        return (static_cast<std::uint32_t>(rgb.r) << 16) | (static_cast<std::uint32_t>(rgb.g) << 8) | static_cast<std::uint32_t>(rgb.b);
    };
    const std::function<std::uint32_t(const Color)> of = [&](const Color name) {return pack(x::design::color(scheme, name));};
    const bool dark = scheme == x::design::Scheme::Dark;

    return {
        of(Color::TerminalBg), of(Color::TerminalFg), of(Color::Muted), of(Color::Line), of(Color::Border),
        of(dark ? Color::Surface : Color::Bg), of(Color::CodeBg), of(dark ? Color::SurfaceHead : Color::Sidebar),
        of(Color::Accent), of(Color::AccentSoft), of(Color::AccentText), of(Color::Warn), of(Color::Danger), of(Color::Ok),
        pack(x::design::terminal_color(scheme, 4)), // info: the blue of the terminal colors
    };
}

xnote::tty::Palette xnote::tty::Painter::palette(const xnote::tty::Style style, const bool dark)
{
    if (style == Style::Phosphor) return PHOSPHOR;
    return xsuite_palette(dark ? x::design::Scheme::Dark : x::design::Scheme::Light);
}

const char* xnote::tty::Painter::styleName(const xnote::tty::Style style)
{
    switch (style) {
        case Style::Rounded:   return "rounded";
        case Style::Rails:     return "rails";
        case Style::Powerline: return "powerline";
        case Style::Plain:     return "plain";
        case Style::Phosphor:  return "phosphor";
    }
    return "rounded";
}

bool xnote::tty::Painter::parseStyle(const std::string_view name, xnote::tty::Style& style)
{
    for (const Style candidate: {Style::Rounded, Style::Rails, Style::Powerline, Style::Plain, Style::Phosphor}) {
        if (name != xnote::tty::Painter::styleName(candidate)) continue;
        style = candidate;
        return true;
    }
    return false;
}

xnote::tty::Painter::Painter(const xnote::tty::Style style, const bool dark, const bool mono): _style(style), _palette(xnote::tty::Painter::palette(style, dark)), _mono(mono) {}

std::uint32_t xnote::tty::Painter::tone_(const xnote::tty::Tone tone) const
{
    switch (tone) {
        case Tone::Info:   return this->_palette.info;
        case Tone::Ok:     return this->_palette.ok;
        case Tone::Warn:   return this->_palette.warn;
        case Tone::Danger: return this->_palette.danger;
        case Tone::Normal: break;
    }
    return this->_palette.fg;
}

xnote::tty::Attr xnote::tty::Painter::attr_(const std::uint32_t fg, const std::uint32_t bg, const std::uint8_t flags) const
{
    if (this->_mono) return {xnote::tty::COLOR_DEFAULT, xnote::tty::COLOR_DEFAULT, flags};
    return {fg, bg, flags};
}

void xnote::tty::Painter::box_(xnote::tty::Grid& grid, const xnote::tty::Rect& rect, const char32_t* set, const xnote::tty::Attr& attr) const
{
    if (rect.w < 2 || rect.h < 2) return;
    grid.put(rect.x, rect.y, set[0], attr);
    grid.put(rect.x + rect.w - 1, rect.y, set[1], attr);
    grid.put(rect.x, rect.y + rect.h - 1, set[2], attr);
    grid.put(rect.x + rect.w - 1, rect.y + rect.h - 1, set[3], attr);
    grid.hline(rect.x + 1, rect.y, rect.w - 2, set[4], attr);
    grid.hline(rect.x + 1, rect.y + rect.h - 1, rect.w - 2, set[4], attr);
    for (int j = 1; j < rect.h - 1; j++) {
        grid.put(rect.x, rect.y + j, set[5], attr);
        grid.put(rect.x + rect.w - 1, rect.y + j, set[5], attr);
    }
}

int xnote::tty::Painter::title(xnote::tty::Grid& grid, const int y, const std::string_view title, const std::string_view info) const
{
    const xnote::tty::Palette& p = this->_palette;
    const int w = grid.cols();
    const std::string name = xnote::tty::text::fit(title, std::max(w - 6, 1));
    const std::string sub = xnote::tty::text::fit(info, std::max(w - 6, 1));

    switch (this->_style) {
        case Style::Rounded: {
            this->box_(grid, {1, y, w - 2, 4}, ROUND, this->attr_(p.accent, p.bg));
            grid.text(3, y + 1, name, this->attr_(p.accent, p.bg, xnote::tty::ATTR_BOLD));
            grid.text(3, y + 2, sub, this->attr_(p.muted, p.bg));
            return 5;
        }
        case Style::Rails: {
            grid.fill(0, y, w, 3, this->attr_(p.fg, p.surface));
            for (int j = 0; j < 3; j++) grid.text(0, y + j, "██", this->attr_(p.accent, p.surface));
            grid.text(4, y, name, this->attr_(p.fg, p.surface, xnote::tty::ATTR_BOLD));
            grid.text(4, y + 1, sub, this->attr_(p.muted, p.surface));
            return 4;
        }
        case Style::Powerline: {
            grid.fill(0, y, w, 1, this->attr_(p.fg, p.head));
            const int end = grid.text(0, y, " " + name + " ", this->attr_(p.accentText, p.accent, xnote::tty::ATTR_BOLD));

            grid.put(end, y, ARROW, this->attr_(p.accent, p.head));
            grid.text(end + 2, y, sub, this->attr_(p.muted, p.head));
            return 2;
        }
        case Style::Plain: {
            grid.text(1, y, "# " + name, this->attr_(p.accent, p.bg, xnote::tty::ATTR_BOLD));
            grid.text(1, y + 1, sub, this->attr_(p.muted, p.bg));
            return 3;
        }
        case Style::Phosphor: {
            this->box_(grid, {1, y, w - 2, 4}, DOUBLE, this->attr_(p.border, p.bg));
            grid.text(3, y + 1, name, this->attr_(p.accent, p.bg, xnote::tty::ATTR_BOLD));
            grid.text(3, y + 2, sub, this->attr_(p.muted, p.bg));
            return 5;
        }
    }
    return 0;
}

xnote::tty::Rect xnote::tty::Painter::panel(xnote::tty::Grid& grid, const xnote::tty::Rect& outer, const std::string_view label) const
{
    const xnote::tty::Palette& p = this->_palette;
    const std::string name = xnote::tty::text::fit(label, std::max(outer.w - 8, 1));

    if (outer.w < 6 || outer.h < 3) return {outer.x, outer.y, std::max(outer.w, 0), std::max(outer.h, 0)};
    switch (this->_style) {
        case Style::Rounded:
        case Style::Phosphor: {
            const char32_t* set = this->_style == Style::Rounded ? ROUND : DOUBLE;
            const xnote::tty::Attr border = this->attr_(this->_style == Style::Rounded ? p.border : p.dim, p.bg);

            this->box_(grid, outer, set, border);
            if (!name.empty()) grid.text(outer.x + 2, outer.y, " " + name + " ", this->attr_(p.accent, p.bg, xnote::tty::ATTR_BOLD));
            return {outer.x + 2, outer.y + 1, outer.w - 4, outer.h - 2};
        }
        case Style::Rails: {
            grid.text(outer.x, outer.y, name, this->attr_(p.accent, p.bg, xnote::tty::ATTR_BOLD));
            for (int j = 1; j < outer.h; j++) grid.put(outer.x, outer.y + j, U'▌', this->attr_(p.border, p.bg));
            return {outer.x + 2, outer.y + 1, outer.w - 3, outer.h - 1};
        }
        case Style::Powerline: {
            const int end = grid.text(outer.x, outer.y, " " + name + " ", this->attr_(p.accentText, p.accent, xnote::tty::ATTR_BOLD));

            grid.put(end, outer.y, ARROW, this->attr_(p.accent, p.bg));
            return {outer.x + 1, outer.y + 1, outer.w - 2, outer.h - 1};
        }
        case Style::Plain: {
            grid.text(outer.x, outer.y, "## " + name, this->attr_(p.accent, p.bg, xnote::tty::ATTR_BOLD));
            return {outer.x + 1, outer.y + 1, outer.w - 1, outer.h - 1};
        }
    }
    return outer;
}

void xnote::tty::Painter::row(xnote::tty::Grid& grid, const int x, const int y, const int w, const std::string_view left, const std::string_view right, const bool selected, const xnote::tty::Tone tone) const
{
    const xnote::tty::Palette& p = this->_palette;
    const int rightCells = xnote::tty::text::cells(right);
    const int leftMax = std::max(w - rightCells - (rightCells > 0 ? 4 : 2), 1); // one blank cell at least between both
    std::uint32_t fg = tone == Tone::Normal ? p.fg : this->tone_(tone);
    std::uint32_t bg = p.bg;
    std::uint8_t flags = 0;
    std::string marker = "  ";

    if (selected) {
        flags = this->_mono || this->_style == Style::Phosphor || this->_style == Style::Plain ? xnote::tty::ATTR_REVERSE : xnote::tty::ATTR_BOLD;
        if (this->_style == Style::Plain) marker = "> ";
        else if (this->_style == Style::Phosphor) marker = "▶ ";
        else marker = "› "; // ›
        if (this->_style == Style::Rounded) bg = p.accentSoft;
        else if (this->_style == Style::Rails || this->_style == Style::Powerline) bg = p.alt;
        if (this->_style != Style::Phosphor && this->_style != Style::Plain) fg = tone == Tone::Normal ? p.fg : fg;
    }
    const xnote::tty::Attr attr = this->attr_(fg, bg, flags);

    grid.fill(x, y, w, 1, attr);
    grid.text(x, y, marker + xnote::tty::text::fit(left, leftMax), attr);
    if (rightCells > 0) grid.text(x + w - rightCells - 1, y, right, selected ? attr : this->attr_(p.muted, bg));
}

void xnote::tty::Painter::text(xnote::tty::Grid& grid, const int x, const int y, const int w, const std::string_view text, const xnote::tty::Tone tone, const bool muted) const
{
    const std::uint32_t fg = muted ? this->_palette.muted : (tone == Tone::Normal ? this->_palette.fg : this->tone_(tone));

    grid.text(x, y, text, this->attr_(fg, this->_palette.bg), w);
}

void xnote::tty::Painter::message(xnote::tty::Grid& grid, const int x, const int y, const int w, const std::string_view text, const xnote::tty::Tone tone) const
{
    const char* icon = "ℹ"; // ℹ

    switch (tone) {
        case Tone::Ok:     icon = "✓"; break; // ✓
        case Tone::Warn:   icon = "⚠"; break; // ⚠
        case Tone::Danger: icon = "✗"; break; // ✗
        default: break;
    }
    const xnote::tty::Attr attr = this->attr_(this->tone_(tone), this->_palette.bg, xnote::tty::ATTR_BOLD);

    grid.fill(x, y, w, 1, attr);
    grid.text(x, y, std::string(icon) + " " + xnote::tty::text::fit(text, std::max(w - 2, 1)), attr, w);
}

void xnote::tty::Painter::keys(xnote::tty::Grid& grid, const int y, const std::vector<xnote::tty::Hint>& hints) const
{
    const xnote::tty::Palette& p = this->_palette;
    const bool bar = this->_style == Style::Powerline || this->_style == Style::Rails;
    const std::function<std::string(const xnote::tty::Hint&)> keyOf = [this](const xnote::tty::Hint& hint) {return this->_style == Style::Plain ? "[" + hint.first + "]" : " " + hint.first + " ";};
    const std::function<int(const xnote::tty::Hint&)> widthOf = [&keyOf](const xnote::tty::Hint& hint) {return xnote::tty::text::cells(keyOf(hint)) + 1 + xnote::tty::text::cells(hint.second);};
    std::size_t help = 0;
    int x = 1;

    while (help < hints.size() && hints[help].first != "?") help++;
    const int kept = help < hints.size() ? widthOf(hints[help]) + 2 : 0; // the help key stays on a narrow terminal: it lists the others

    grid.fill(0, y, grid.cols(), 1, this->attr_(p.muted, bar ? p.head : p.bg));
    for (std::size_t i = 0; i < hints.size(); i++) {
        const xnote::tty::Hint& hint = hints[i];
        const std::string key = keyOf(hint);

        if (x + widthOf(hint) + (i < help ? kept : 0) > grid.cols()) {
            if (i >= help || help == hints.size()) break;
            i = help - 1; // no room for more: the help key comes next
            continue;
        }
        if (this->_style == Style::Plain) x = grid.text(x, y, key, this->attr_(p.accent, p.bg, xnote::tty::ATTR_BOLD));
        else x = grid.text(x, y, key, this->attr_(p.accentText, p.accent, xnote::tty::ATTR_BOLD));
        x = grid.text(x + 1, y, hint.second, this->attr_(p.muted, bar ? p.head : p.bg)) + 2;
    }
}

void xnote::tty::Painter::cursor(xnote::tty::Grid& grid, const int x, const int y) const
{
    xnote::tty::Cell cell = grid.at(x, y);

    cell.attr.flags |= xnote::tty::ATTR_REVERSE;
    grid.put(x, y, cell.ch == 0 ? U' ' : cell.ch, cell.attr);
}
