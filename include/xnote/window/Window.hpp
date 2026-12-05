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
##  @file Window.hpp

File Description:
##  Choice of the window backend: the chain, the candidates of each system
\**************************************************************/

#ifndef WINDOW_H
    #define WINDOW_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _cold, _nodiscard
    #include "xnote/window/IWindow.hpp"     // xnote::window::IWindow, WindowOptions
    #include <string_view>                  // std::string_view
    #include <functional>                   // std::function
    #include <string>                       // std::string
    #include <memory>                       // std::unique_ptr
    #include <vector>                       // std::vector

namespace xnote::window { // namespace start
//----------------------------------------------------------------//
/* TYPE */

// --window <auto|webview|app|browser|none>
enum class Choice {
    Auto, // the chain below
    Webview, // system webview only
    App, // Chromium-like --app only
    Browser, // default browser only
    None, // no window: the core prints the address (serve / --tty)
};

// The kind of a candidate, in the order of the chain (SPEC "UI")
enum class Kind {
    Webview = 0,
    App = 1,
    Browser = 2,
};

// One backend a system offers. available() is cheap (a library or a binary is found), make() builds it (it may throw)
struct Candidate {
    Kind kind = Kind::Browser;
    std::string name; // "webkitgtk", "chromium", "browser"...
    std::function<bool()> available; // false: skipped, the next one is tried
    std::function<std::unique_ptr<IWindow>(const WindowOptions&)> make;
};

//----------------------------------------------------------------//
/* FUNCTION */

// "auto", "webview", "app", "browser", "none": WindowInvalidChoice for anything else
_cold _nodiscard Choice parse_choice(const std::string_view text);

// The candidates of this system, webview first, defined by window/linux/Candidates.cpp or window/windows/Candidates.cpp (the browser is always the last one)
_cold _nodiscard std::vector<Candidate> platform_candidates(void);

// The first available candidate of the choice: Auto goes webview, app, browser; a sensitive base skips the backends that leave traces.
// nullptr: Choice::None, or Auto with nothing usable (the core then serves / goes --tty). A forced choice that is unavailable throws WindowNoBackend;
// a forced browser for a sensitive base throws WindowSensitiveRefused. Tests give their own candidates.
_cold _nodiscard std::unique_ptr<IWindow> choose_window(const Choice choice, const WindowOptions& options, const std::vector<Candidate>& candidates);

// choose_window with platform_candidates()
_cold _nodiscard std::unique_ptr<IWindow> make_window(const Choice choice = Choice::Auto, const WindowOptions& options = {});

} // namespace end
#endif /* WINDOW_H */
