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
##  @file Grid.hpp

File Description:
##  Grid of character cells: what a screen draws on, and its ANSI rendering at a color depth
\**************************************************************/

#ifndef GRID_H
    #define GRID_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>     // _cold, _hot, _nodiscard
    #include "TtyType.hpp"         // Attr, Cell, Depth
    #include <string_view>         // std::string_view
    #include <string>              // std::string
    #include <vector>              // std::vector

namespace xnote::tty { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// cols x rows cells; every write is clipped to the grid
class Grid {
    private:
        int _cols = 0;
        int _rows = 0;
        std::vector<xnote::tty::Cell> _cells;

    public:
        // ---------- Pre-Function -------- //
        _cold void resize(const int cols, const int rows); // every cell blank
        _hot void clear(const xnote::tty::Attr& attr = {}); // every cell a space of this attribute
        _hot void put(const int x, const int y, const char32_t ch, const xnote::tty::Attr& attr); // a wide character takes 2 cells
        _hot int text(const int x, const int y, const std::string_view utf8, const xnote::tty::Attr& attr, const int maxCells = -1); // the x after the text
        _hot void fill(const int x, const int y, const int w, const int h, const xnote::tty::Attr& attr, const char32_t ch = U' ');
        _hot void hline(const int x, const int y, const int w, const char32_t ch, const xnote::tty::Attr& attr);
        _hot _nodiscard const xnote::tty::Cell& at(const int x, const int y) const;
        _hot void recolor(const int x, const int y, const int w, const xnote::tty::Attr& attr); // keep the characters of w cells of a row, change their attribute

        /* output */
        _cold _nodiscard std::string line(const int y) const; // the characters of a row, no attribute, trailing spaces cut
        _cold _nodiscard std::string plain(void) const; // every row, "\n" between
        _cold _nodiscard std::vector<std::string> render(const xnote::tty::Depth depth) const; // one string per row: its SGR codes and text, no cursor move

        // ------------ Function ---------- //
        /* getter */
        _hot _nodiscard inline int cols(void) const {return this->_cols;};
        _hot _nodiscard inline int rows(void) const {return this->_rows;};

        // ---------- Constructor --------- //
        Grid() = default;
        Grid(const int cols, const int rows) {this->resize(cols, rows);};
};

//----------------------------------------------------------------//
/* FUNCTION */

// The SGR parameters (without ESC [ and m) that set an attribute at a depth, "0" first: always a full state
_cold _nodiscard std::string sgr(const xnote::tty::Attr& attr, const xnote::tty::Depth depth);

} // namespace end
#endif /* GRID_H */
