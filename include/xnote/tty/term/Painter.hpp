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
##  @file Painter.hpp

File Description:
##  The 5 TTY styles: the palette and how each one draws the title, a panel, a row, a message and the key hints
\**************************************************************/

#ifndef PAINTER_H
    #define PAINTER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>     // _cold, _hot, _nodiscard
    #include "../TtyType.hpp"      // Style, Palette, Rect, Tone
    #include "Grid.hpp"            // xnote::tty::Grid
    #include <string_view>         // std::string_view
    #include <utility>             // std::pair
    #include <string>              // std::string
    #include <vector>              // std::vector

namespace xnote::tty { // namespace start
//----------------------------------------------------------------//
/* TYPEDEF */

// A key and what it does: ("Enter", "open")
using Hint = std::pair<std::string, std::string>;

//----------------------------------------------------------------//
/* CLASS */

// The xsuite graphite + signal green palette (dark or light) and the drawing rules of one style. `mono` (NO_COLOR): no color
// carries a meaning, a selected row is reversed. The Phosphor style is always dark
class Painter {
    private:
        xnote::tty::Style _style;
        xnote::tty::Palette _palette;
        bool _mono;

        // ---------- Pre-Function -------- //
        _hot _nodiscard std::uint32_t tone_(const xnote::tty::Tone tone) const; // the color of a tone
        _hot _nodiscard xnote::tty::Attr attr_(const std::uint32_t fg, const std::uint32_t bg = xnote::tty::COLOR_DEFAULT, const std::uint8_t flags = 0) const; // colors dropped when mono
        _hot void box_(xnote::tty::Grid& grid, const xnote::tty::Rect& rect, const char32_t* set, const xnote::tty::Attr& attr) const; // corners tl tr bl br, then horizontal and vertical

    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static xnote::tty::Palette palette(const xnote::tty::Style style, const bool dark);
        _cold _nodiscard static const char* styleName(const xnote::tty::Style style); // rounded, rails, powerline, plain, phosphor
        _cold _nodiscard static bool parseStyle(const std::string_view name, xnote::tty::Style& style); // false: unknown

        /* drawing */
        _cold int title(xnote::tty::Grid& grid, const int y, const std::string_view title, const std::string_view info) const; // the rows used
        _cold _nodiscard xnote::tty::Rect panel(xnote::tty::Grid& grid, const xnote::tty::Rect& outer, const std::string_view label) const; // the frame; the inner rectangle
        _hot void row(xnote::tty::Grid& grid, const int x, const int y, const int w, const std::string_view left, const std::string_view right, const bool selected, const xnote::tty::Tone tone = xnote::tty::Tone::Normal) const;
        _hot void text(xnote::tty::Grid& grid, const int x, const int y, const int w, const std::string_view text, const xnote::tty::Tone tone = xnote::tty::Tone::Normal, const bool muted = false) const;
        _cold void message(xnote::tty::Grid& grid, const int x, const int y, const int w, const std::string_view text, const xnote::tty::Tone tone) const; // one line with the icon of the tone
        _cold void keys(xnote::tty::Grid& grid, const int y, const std::vector<xnote::tty::Hint>& hints) const; // the hints of a row, cut to the width
        _hot void cursor(xnote::tty::Grid& grid, const int x, const int y) const; // a reversed cell: the caret of an input

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline xnote::tty::Style style(void) const           {return this->_style;};
        _cold _nodiscard inline const xnote::tty::Palette& colors(void) const {return this->_palette;};
        _cold inline void background(xnote::tty::Grid& grid) const            {grid.clear(this->attr_(this->_palette.fg, this->_palette.bg));}; // the whole grid

        // ---------- Constructor --------- //
        Painter(const xnote::tty::Style style, const bool dark, const bool mono);
};

} // namespace end
#endif /* PAINTER_H */
