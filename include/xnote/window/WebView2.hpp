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
##  @file WebView2.hpp

File Description:
##  WebView2 window (Windows): InPrivate, temp profile wiped on close, navigation limited to the core's origin
\**************************************************************/

#ifndef WEBVIEW2_H
    #define WEBVIEW2_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _cold, _nodiscard
    #include "xnote/window/IWindow.hpp"     // xnote::window::IWindow, WindowOptions
    #include <filesystem>                   // std::filesystem::path
    #include <atomic>                       // std::atomic
    #include <string>                       // std::string

namespace xnote::window { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// The window of the WebView2 runtime (Edge Evergreen), through its COM API: no library, WebView2Loader.dll loaded at run time.
// Everything runs on the thread that calls open() and wait() (the one with the message loop); close() works from any thread.
class WebView2Window final: public xnote::window::IWindow {
    private:
        WindowOptions _options;
        std::string _origin; // the launch URL: the only origin the window may show
        std::filesystem::path _folder; // user data folder (temp), wiped on close
        void* _window = nullptr; // HWND
        void* _controller = nullptr; // ICoreWebView2Controller
        void* _webview = nullptr; // ICoreWebView2
        bool _com = false; // CoInitializeEx done by this object
        std::atomic<bool> _closing{false};

        // ---------- Pre-Function -------- //
        void cleanup(void) noexcept; // controller closed, window destroyed, folder wiped (about 3 s of retries while the browser process lets go of its files)

    public:
        // ---------- Pre-Function -------- //
        _cold void open(const std::string& url) override; // WindowInvalidUrl, WindowOpenFailed (the HRESULT is in the message)
        _cold void wait(void) override; // the message loop, until the window closes, then the cleanup
        _cold void close(void) noexcept override; // any thread: asks the window to close (WM_CLOSE)
        _cold bool focus(void) noexcept override; // brings the window to the front
        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard bool tracksClose(void) const noexcept override  {return true;};
        _cold _nodiscard bool leavesTraces(void) const noexcept override {return false;}; // InPrivate, and the data folder is wiped (a crash leaves it: swept by the next start)
        _cold _nodiscard std::string name(void) const override           {return "webview2";};

        // ------------ Operator ---------- //
        WebView2Window& operator=(const WebView2Window& other) = delete;
        WebView2Window& operator=(WebView2Window&& other) = delete;

        // ---------- Constructor --------- //
        explicit WebView2Window(WindowOptions options);
        WebView2Window(const WebView2Window& other) = delete;
        WebView2Window(WebView2Window&& other) = delete;

        // ----------- Destructor --------- //
        ~WebView2Window() override;
};

} // namespace end
#endif /* WEBVIEW2_H */
