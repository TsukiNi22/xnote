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
##  @file ITerminal.hpp

File Description:
##  The terminal the UI draws on: raw mode, size, colors, bytes in and out (a fake one in the unit tests)
\**************************************************************/

#ifndef ITERMINAL_H
    #define ITERMINAL_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>     // _cold, _hot, _nodiscard
    #include "TtyType.hpp"         // Size, Depth
    #include <string_view>         // std::string_view
    #include <functional>          // std::function
    #include <cstdint>             // std::uint8_t
    #include <cstddef>             // std::size_t
    #include <memory>              // std::unique_ptr
    #include <span>                // std::span

namespace xnote::tty { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class ITerminal {
    public:
        static constexpr std::size_t END = static_cast<std::size_t>(-1); // read: the input is closed

        // ---------- Pre-Function -------- //
        _cold virtual void enter(void) = 0; // raw mode (no echo, no signal keys), the alternate screen, no cursor, mouse and UTF-8; TtyTerminalFailed
        _cold virtual void leave(void) noexcept = 0; // everything enter() changed, back (idempotent)
        _cold _nodiscard virtual xnote::tty::Size size(void) const = 0; // read each time: a resize is seen by the loop
        _cold _nodiscard virtual xnote::tty::Depth depth(void) const = 0;
        _hot _nodiscard virtual std::size_t read(const std::span<std::uint8_t> out, const int timeoutMs) = 0; // bytes read (0 = timeout, END = closed); the caller wipes `out`
        _hot virtual void write(const std::string_view bytes) = 0;

        // ------------ Operator ---------- //
        ITerminal& operator=(const ITerminal& other) = delete;
        ITerminal& operator=(ITerminal&& other) = delete;

        // ---------- Constructor --------- //
        ITerminal() = default;
        ITerminal(const ITerminal& other) = delete;
        ITerminal(ITerminal&& other) = delete;

        // ----------- Destructor --------- //
        virtual ~ITerminal() = default;
};

//----------------------------------------------------------------//
/* FUNCTION */

// NO_COLOR (set, not empty): None. COLORTERM truecolor / 24bit: TrueColor. TERM dumb or empty: None, "256color": Ansi256, else Ansi16.
// `env` gives the value of a variable (nullptr when unset). Windows: TrueColor (virtual terminal processing) unless NO_COLOR
_cold _nodiscard xnote::tty::Depth detect_depth(const std::function<const char*(const char*)>& env, const bool windows = false);

// Standard input and output are a terminal
_cold _nodiscard bool is_terminal(void);

// The terminal of the process (platform file: linux/ or windows/); TtyNoTerminal when there is none
_cold _nodiscard std::unique_ptr<xnote::tty::ITerminal> make_terminal(void);

} // namespace end
#endif /* ITERMINAL_H */
