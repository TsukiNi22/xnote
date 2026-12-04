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
##  @file IWindow.hpp

File Description:
##  Interface of a window backend: shows the launch URL, tells when the user closes it
\**************************************************************/

#ifndef IWINDOW_H
    #define IWINDOW_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <string>          // std::string

namespace xnote::window { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Backends: the default browser (milestone M1), then WebKitGTK / WebView2 and Chromium --app (M3)
class IWindow {
    public:
        // ---------- Pre-Function -------- //
        virtual void open(const std::string& url) = 0; // show this page (the launch URL), WindowInvalidUrl or WindowOpenFailed
        virtual void wait(void) = 0; // block until the user closes the window; at once when tracksClose() is false
        virtual void close(void) noexcept = 0; // close the window and make wait() return; no effect when already closed
        _cold _nodiscard virtual bool tracksClose(void) const noexcept = 0; // false: the backend cannot see the window close (a browser), the core waits for a signal
        _cold _nodiscard virtual std::string name(void) const = 0; // ex: "browser"

        // ------------ Operator ---------- //
        IWindow& operator=(const IWindow& other) = delete;
        IWindow& operator=(IWindow&& other) = delete;

        // ---------- Constructor --------- //
        IWindow() = default;
        IWindow(const IWindow& other) = delete;
        IWindow(IWindow&& other) = delete;

        // ----------- Destructor --------- //
        virtual ~IWindow() = default;
};

} // namespace end
#endif /* IWINDOW_H */
