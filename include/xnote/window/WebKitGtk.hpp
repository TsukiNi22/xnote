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
##  @file WebKitGtk.hpp

File Description:
##  Window on WebKitGTK (6.0 on GTK 4, else 4.1 on GTK 3), loaded with dlopen (Linux)
\**************************************************************/

#ifndef WEBKITGTK_H
    #define WEBKITGTK_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _cold, _nodiscard
    #include "xnote/window/IWindow.hpp"     // xnote::window::IWindow, WindowOptions
    #include <string_view>                  // std::string_view
    #include <memory>                       // std::unique_ptr
    #include <string>                       // std::string
    #include <vector>                       // std::vector

namespace xnote::window { // namespace start
//----------------------------------------------------------------//
/* TYPE */

// The libraries of one GTK generation: the webview, GTK, then GObject and GLib (their symbols are taken with dlsym, nothing is linked)
struct GtkLibraries {
    bool gtk4 = false;
    std::string webkit;
    std::string gtk;
    std::string gobject;
    std::string glib;
};

// The symbols and the widgets (WebKitGtk.cpp)
struct WebKitGtkState;

//----------------------------------------------------------------//
/* FUNCTION */

// GTK 4 + WebKitGTK 6.0 first, then GTK 3 + WebKitGTK 4.1
_cold _nodiscard std::vector<GtkLibraries> default_gtk_libraries(void);

// Does the address belong to this origin ("http://127.0.0.1:5000")? The origin itself, a path, a query or a fragment of it, or about:blank
_cold _nodiscard bool same_origin(const std::string_view origin, const std::string_view uri);

// "http://host:port" of an address: empty when it has no authority
_cold _nodiscard std::string origin_of(const std::string_view url);

//----------------------------------------------------------------//
/* CLASS */

// The GTK loop runs in wait(), on the main thread. The context is ephemeral: no cache, cookie or storage on disk. Only the origin of the launch URL is shown,
// other links and new windows are blocked, the context menu is off, the inspector is on only in Debug builds
class WebKitGtk final: public xnote::window::IWindow {
    private:
        std::unique_ptr<xnote::window::WebKitGtkState> _state;

    public:
        // ---------- Pre-Function -------- //
        _cold void open(const std::string& url) override; // WindowInvalidUrl, WindowOpenFailed (no display)
        _cold void wait(void) override; // the GTK loop, until the window is closed or close() is called
        _cold void close(void) noexcept override; // any thread
        _cold bool focus(void) noexcept override; // any thread: asks the GTK loop to present the window
        _cold _nodiscard std::string name(void) const override;

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard bool tracksClose(void) const noexcept override  {return true;};
        _cold _nodiscard bool leavesTraces(void) const noexcept override {return false;};

        // ------------ Operator ---------- //
        WebKitGtk& operator=(const WebKitGtk& other) = delete;
        WebKitGtk& operator=(WebKitGtk&& other) = delete;

        // ---------- Constructor --------- //
        // Loads the first generation whose four libraries are there: WindowNoBackend when none (the chain goes on)
        WebKitGtk(const WindowOptions& options, const std::vector<GtkLibraries>& libraries);
        explicit WebKitGtk(const WindowOptions& options);
        WebKitGtk(const WebKitGtk& other) = delete;
        WebKitGtk(WebKitGtk&& other) = delete;

        // ----------- Destructor --------- //
        ~WebKitGtk() override;
};

} // namespace end
#endif /* WEBKITGTK_H */
