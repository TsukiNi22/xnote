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
##  @file Chromium.hpp

File Description:
##  Chromium-like --app window (Chromium, Chrome, Edge, Brave) with a profile folder in RAM
\**************************************************************/

#ifndef CHROMIUM_H
    #define CHROMIUM_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _nodiscard
    #include "xnote/window/ChildProcess.hpp" // xnote::window::ChildProcess
    #include "xnote/window/IWindow.hpp"      // xnote::window::IWindow, WindowOptions
    #include <string_view>                   // std::string_view
    #include <filesystem>                    // std::filesystem::path
    #include <string>                        // std::string
    #include <vector>                        // std::vector
    #include <mutex>                         // std::mutex

namespace xnote::window { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// Root of the RAM profiles. Linux: $XDG_RUNTIME_DIR (a tmpfs), else /dev/shm. Windows: the temp folder (a disk), refused (WindowProfileRefused) when sensitive.
// WindowProfileFailed when no usable folder exists. Defined by window/platform/<os>/ProfileRoot.cpp
_cold _nodiscard std::filesystem::path profile_root(const bool sensitive);

// Separator of the folders of the PATH, and whether a regular file can be started (Linux: an execute bit). Per system
_cold _nodiscard char path_separator(void) noexcept;
_cold _nodiscard bool is_executable(const std::filesystem::file_status& status) noexcept;

// The first of these names found in the PATH (Linux: chromium, chromium-browser, google-chrome, brave-browser...; Windows: given by 3.B, Edge first); empty: none
_cold _nodiscard std::filesystem::path find_executable(const std::vector<std::string>& names, const std::string_view pathList);

// The argument array, no shell: argv[0] is the program. --app=<url> --user-data-dir=<profile> --no-first-run --no-default-browser-check
// --disable-extensions --disable-sync --disable-background-networking --disk-cache-size=1 --incognito ... then the window size
_cold _nodiscard std::vector<std::string> chromium_arguments(const std::filesystem::path& program, const std::string& url, const std::filesystem::path& profile, const WindowOptions& options);

//----------------------------------------------------------------//
/* CLASS */

// A private profile folder: created 0700 under profile_root(), wiped (files overwritten with zeros, then removed) by wipe() and by the destructor
class RamProfile final {
    private:
        std::filesystem::path _path; // empty when not created or already wiped
        std::mutex _mutex; // wait() and close() may both wipe

    public:
        // ---------- Pre-Function -------- //
        _cold void create(const bool sensitive); // WindowProfileRefused or WindowProfileFailed
        _cold void wipe(void) noexcept; // no effect when there is no folder
        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard const std::filesystem::path& path(void) const noexcept {return this->_path;};

        // ------------ Operator ---------- //
        RamProfile& operator=(const RamProfile& other) = delete;
        RamProfile& operator=(RamProfile&& other) = delete;

        // ---------- Constructor --------- //
        RamProfile() = default;
        RamProfile(const RamProfile& other) = delete;
        RamProfile(RamProfile&& other) = delete;

        // ----------- Destructor --------- //
        ~RamProfile();
};

// The window: starts the browser as a child tied to the core (it dies with it), waits for it, wipes the profile when it ends
class Chromium final: public xnote::window::IWindow {
    private:
        std::filesystem::path _program; // the browser binary
        WindowOptions _options;
        RamProfile _profile;
        xnote::window::ChildProcess _child;

    public:
        // ---------- Pre-Function -------- //
        _cold void open(const std::string& url) override; // WindowInvalidUrl, WindowProfileRefused, WindowProfileFailed, WindowSpawnFailed
        _cold void wait(void) override; // until the child ends, then the profile is wiped
        _cold void close(void) noexcept override; // ends the child, wipes the profile
        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard bool tracksClose(void) const noexcept override  {return true;};
        _cold _nodiscard bool leavesTraces(void) const noexcept override {return false;}; // the profile is in RAM and wiped
        _cold _nodiscard std::string name(void) const override           {return "chromium";};
        _cold bool focus(void) noexcept override                         {return false;}; // false: a Chromium window cannot be raised from outside (the core serves a page that does it)

        // ------------ Operator ---------- //
        Chromium& operator=(const Chromium& other) = delete;
        Chromium& operator=(Chromium&& other) = delete;

        // ---------- Constructor --------- //
        Chromium(std::filesystem::path program, WindowOptions options);
        Chromium(const Chromium& other) = delete;
        Chromium(Chromium&& other) = delete;

        // ----------- Destructor --------- //
        ~Chromium() override;
};

} // namespace end
#endif /* CHROMIUM_H */
