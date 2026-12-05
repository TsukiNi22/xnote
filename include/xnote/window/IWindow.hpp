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
/* TYPE */

// What the core tells a backend when it builds it
struct WindowOptions {
    std::string title = "xnote"; // title of the window
    int width = 1280; // first size, in pixels
    int height = 800;
    bool sensitive = false; // the base is sealed or above level 0: a backend that leaves traces (the default browser, a profile on disk) refuses
    bool devtools = false; // inspector, honoured in Debug builds only
};

//----------------------------------------------------------------//
/* CLASS */

// Backends: WebKitGTK / WebView2 (system webview), Chromium-like --app, the default browser (see Window.hpp for the chain)
class IWindow {
    public:
        // ---------- Pre-Function -------- //
        virtual void open(const std::string& url) = 0; // show this page (the launch URL), WindowInvalidUrl, WindowSensitiveRefused or WindowOpenFailed
        virtual void wait(void) = 0; // block until the user closes the window; at once when tracksClose() is false; the GTK loop of the webview runs here, on the main thread
        virtual void close(void) noexcept = 0; // close the window (and wipe what it keeps) and make wait() return; any thread; no effect when already closed
        _cold _nodiscard virtual bool tracksClose(void) const noexcept = 0; // false: the backend cannot see the window close (a browser), the core waits for a signal
        _cold _nodiscard virtual std::string name(void) const = 0; // ex: "browser", "webkitgtk", "chromium"

        // ------------ Function ---------- //
        virtual bool focus(void) noexcept                               {return false;}; // raise the running window (a second launch of the same base); false: the backend cannot; any thread
        _cold _nodiscard virtual bool leavesTraces(void) const noexcept {return true;}; // true (the safe default): cache, cookies or history may stay outside xnote's wipe, never used for a sensitive base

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
