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
##  @file TextEditor.hpp

File Description:
##  A small multi-line text editor drawn in the terminal: the way to write a page of an encrypted base without a temporary file
\**************************************************************/

#ifndef TEXTEDITOR_H
    #define TEXTEDITOR_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>         // _cold, _hot, _nodiscard
    #include "../term/Painter.hpp"     // xnote::tty::Painter
    #include "../term/Grid.hpp"        // xnote::tty::Grid
    #include "../TtyType.hpp"          // Key, Rect
    #include <string_view>             // std::string_view
    #include <cstddef>                 // std::size_t
    #include <string>                  // std::string
    #include <vector>                  // std::vector

namespace xnote::tty { // namespace start
//----------------------------------------------------------------//
/* ENUM */

enum class EditResult: std::uint8_t {
    Editing,
    Save, // Ctrl+S
    Cancel, // Esc (twice when the text changed)
    Discard, // the first Esc of a changed text: the caller says "Esc again to discard"
};

//----------------------------------------------------------------//
/* CLASS */

// Lines of code points, a caret, vertical scroll. The text lives in this object only (memory), never in a file
class TextEditor {
    private:
        std::vector<std::u32string> _lines = {U""};
        std::size_t _cx = 0; // caret column, in code points
        std::size_t _cy = 0;
        std::size_t _top = 0; // first visible line
        bool _dirty = false;
        bool _discard = false; // the first Esc was seen

        // ---------- Pre-Function -------- //
        _hot void clamp_(void);

    public:
        // ---------- Pre-Function -------- //
        _cold void set(const std::string_view utf8); // replaces the text (the caret at the end), clean
        _cold _nodiscard std::string text(void) const; // UTF-8, lines joined by "\n"
        _hot xnote::tty::EditResult handle(const xnote::tty::Key& key);
        _cold void draw(xnote::tty::Grid& grid, const xnote::tty::Rect& rect, const xnote::tty::Painter& painter); // scrolls to keep the caret visible
        _cold void wipe(void); // the text zeroed and dropped

        // ------------ Function ---------- //
        /* getter */
        _cold inline void unsaved(void)                          {this->_dirty = true;}; // the text is nowhere else: Esc asks first
        _hot _nodiscard inline bool dirty(void) const            {return this->_dirty;};
        _hot _nodiscard inline std::size_t lineCount(void) const {return this->_lines.size();};
        _hot _nodiscard inline std::size_t line(void) const      {return this->_cy;};
        _hot _nodiscard inline std::size_t column(void) const    {return this->_cx;};

        // ----------- Destructor --------- //
        ~TextEditor();
};

} // namespace end
#endif /* TEXTEDITOR_H */
