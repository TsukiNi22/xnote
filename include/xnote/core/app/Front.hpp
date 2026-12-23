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
##  @file Front.hpp

File Description:
##  What the user sees: a window, the terminal or the address; the rules that choose it from the role
\**************************************************************/

#ifndef FRONT_H
    #define FRONT_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                  // _cold, _nodiscard
    #include "../../install/wizard/Roles.hpp"   // xnote::install::AppRole
    #include "../../install/InstallType.hpp"    // xnote::install::BaseEntry
    #include "../CoreType.hpp"                  // xnote::core::Role
    #include <string_view>                      // std::string_view
    #include <cstdint>                          // std::uint8_t
    #include <vector>                           // std::vector
    #include <string>                           // std::string

namespace xnote::core { // namespace start
//----------------------------------------------------------------//
/* ENUM */

enum class Front: std::uint8_t {
    Window,  // a window or the browser on the local server
    Terminal,// the terminal UI
    Address, // the address is printed (a script, a remote shell, another browser)
};

//----------------------------------------------------------------//
/* FUNCTION */

// Does the window chain have to refuse a backend that leaves traces (the default browser, a profile on disk)?
//  main role: the main app opens Open bases only: no
//  serve: no window at all, nothing to refuse (true: the strictest answer)
//  launcher: yes when the base of the command line is sealed, when any base of the install is not Open or cannot be read, and for an
//  install that holds no base at all and no Open base given (a sealed one can be created from the picker); no when only Open bases
//  exist (the listed ones, plus `openHeld`: a plain base or the demo the app holds open)
_cold _nodiscard bool window_sensitive(const xnote::install::AppRole role, const std::vector<xnote::install::BaseEntry>& entries, const bool sealedGiven, const bool openHeld);

// The name a backend gives itself (IWindow::name) to the kind of GET /session: webview (webkitgtk-*, webview2), app (chromium, edge...), browser
_cold _nodiscard std::string window_kind(const std::string_view name);

// The front-end of the run. `backend`: a window backend was found; `terminal`: stdin and stdout are a terminal
//  --tty: the terminal (--window is ignored, said on stderr); xnote serve: the address; --no-window or --window none: the address
//  (asked: no terminal behind it); otherwise a window when there is a backend, else the terminal when there is one, else the address
_cold _nodiscard xnote::core::Front pick_front(const xnote::core::Role role, const bool noWindow, const std::string_view choice, const bool backend, const bool terminal);

} // namespace end

#endif /* FRONT_H */
