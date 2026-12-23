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
##  @file Panic.hpp

File Description:
##  The panic key (Esc pressed 3 times within 1.2 s) and the sequence that erases the terminal
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#ifndef PANIC_H
    #define PANIC_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>     // _cold, _hot, _nodiscard
    #include <string_view>         // std::string_view
    #include <cstddef>             // std::size_t
    #include <chrono>              // std::chrono::steady_clock
    #include <vector>              // std::vector

namespace xnote::tty { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Same rule as the web page (guard.press): PRESSES Escape presses within WINDOW. The caller decides when the key is armed
class PanicKeys {
    private:
        std::vector<std::chrono::steady_clock::time_point> _presses;

    public:
        static constexpr std::size_t PRESSES = 3;
        static constexpr std::chrono::milliseconds WINDOW = std::chrono::milliseconds(1200);

        // ---------- Pre-Function -------- //
        _hot _nodiscard bool press(const std::chrono::steady_clock::time_point now); // true on the PRESSES-th press within WINDOW (the count restarts)

        // ------------ Function ---------- //
        _cold inline void reset(void) {this->_presses.clear();};
};

//----------------------------------------------------------------//
/* FUNCTION */

// What erases a terminal: leave the alternate screen, clear the screen and the scrollback (ESC [ 3 J), the cursor home and visible,
// the mouse and the paste modes off, the attributes reset, then a full reset (ESC c)
_cold _nodiscard inline std::string_view panic_sequence(void) {return "\x1b[?1000l\x1b[?1006l\x1b[?2004l\x1b[?1049l\x1b[0m\x1b[2J\x1b[3J\x1b[H\x1b[?25h\x1b" "c";};

} // namespace end
#endif /* PANIC_H */
