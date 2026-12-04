/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file Window.hpp

File Description:
##  Choice of the window backend
\**************************************************************/

#ifndef WINDOW_H
    #define WINDOW_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _cold, _nodiscard
    #include "xnote/window/IWindow.hpp"     // xnote::window::IWindow
    #include "xnote/window/Browser.hpp"     // xnote::window::Browser
    #include <memory>                       // std::unique_ptr

namespace xnote::window { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// The backend of this system. Order of the spec: system webview, Chromium-like --app, default browser; only the browser exists
// until milestone M3. The browser is never used for a sensitive base (milestone M2 checks it before the call)
_cold _nodiscard inline std::unique_ptr<xnote::window::IWindow> make_window(void) {return std::make_unique<xnote::window::Browser>();};

} // namespace end
#endif /* WINDOW_H */
