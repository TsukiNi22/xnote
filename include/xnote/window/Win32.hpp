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
##  @file Win32.hpp

File Description:
##  Windows helpers of the window module: command line, origin rule, Edge and WebView2 lookup, console close hook
\**************************************************************/

#ifndef WIN32_H
    #define WIN32_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _cold, _nodiscard
    #include <string_view>                  // std::string_view
    #include <filesystem>                   // std::filesystem::path
    #include <functional>                   // std::function
    #include <string>                       // std::string, std::wstring
    #include <vector>                       // std::vector

namespace xnote::window { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// Defined by window/windows/Win32.cpp (Windows builds only; same_origin and quote_argument are pure and tested under wine)

// The command line of CreateProcessW for an argument array, quoted the way CommandLineToArgvW reads it back (no shell involved)
_cold _nodiscard std::string quote_argument(const std::string& argument);
_cold _nodiscard std::wstring command_line(const std::vector<std::string>& argv);

// UTF-8 to UTF-16 (an invalid byte becomes U+FFFD)
_cold _nodiscard std::wstring widen(const std::string_view text);

// The window may only show the origin it was opened on: same scheme (http / https), same host (case-insensitive), same port (80 / 443 by default)
_cold _nodiscard bool same_origin(const std::string_view allowed, const std::string_view address) noexcept;

// First of the paths that is a regular file (empty: none)
_cold _nodiscard std::filesystem::path first_existing(const std::vector<std::filesystem::path>& paths);

// Where msedge.exe may be, in order: App Paths of the registry (machine, then user), Program Files (x86), Program Files
_cold _nodiscard std::vector<std::filesystem::path> edge_candidates(void);

// msedge.exe (empty: Edge is not installed)
_cold _nodiscard std::filesystem::path edge_executable(void);

// The folder of xnote.exe, where WebView2Loader.dll is shipped (the loader is never searched in the PATH: no planted library)
_cold _nodiscard std::filesystem::path executable_folder(void);

// WebView2 is usable: WebView2Loader.dll next to xnote.exe loads and the runtime (Evergreen) is installed
_cold _nodiscard bool webview2_available(void);

// A function of WebView2Loader.dll (nullptr: the loader is not there or has no such function); the library stays loaded for the life of the process
_cold _nodiscard void* webview2_loader_symbol(const char* name);

// Called when the console closes, the user logs off or the system shuts down (SetConsoleCtrlHandler); the callback runs on a system thread
// and must return fast (Windows ends the process a few seconds after a close event). false: the hook could not be set. An empty function removes it.
_cold bool on_console_close(std::function<void()> callback);

} // namespace end
#endif /* WIN32_H */
