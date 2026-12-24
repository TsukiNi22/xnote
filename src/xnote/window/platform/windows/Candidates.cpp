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
##  @file Candidates.cpp

File Description:
##  Window backends of this system, webview first: WebView2, Edge --app, the default browser (Windows)
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/WebView2.hpp"
#include "xnote/window/Chromium.hpp"
#include "xnote/window/Browser.hpp"
#include "xnote/window/Window.hpp"
#include "xnote/window/Win32.hpp"
#include <memory>
#include <vector>

char xnote::window::path_separator(void) noexcept // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return ';';
}

bool xnote::window::is_executable(const std::filesystem::file_status& status) noexcept // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    (void)status; // the extension says what starts
    return true;
}

std::vector<xnote::window::Candidate> xnote::window::platform_candidates(void)
{
    std::vector<xnote::window::Candidate> candidates;

    /* WebView2: the loader next to xnote.exe and the Evergreen runtime. Not there: the next one is tried */
    candidates.push_back({xnote::window::Kind::Webview, "webview2", []() {return xnote::window::webview2_available();}, [](const xnote::window::WindowOptions& options) -> std::unique_ptr<xnote::window::IWindow> {return std::make_unique<xnote::window::WebView2Window>(options);}});

    /* Edge --app: a temp profile on disk, so never for a sensitive base (the chain goes on; forced with --window app, the answer is WindowSensitiveRefused) */
    candidates.push_back({xnote::window::Kind::App, "edge", []() {return !xnote::window::edge_executable().empty();}, [](const xnote::window::WindowOptions& options) -> std::unique_ptr<xnote::window::IWindow> {
        if (options.sensitive) throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowSensitiveRefused, "the Edge window keeps its profile on disk: not for a sensitive base");
        return std::make_unique<xnote::window::Chromium>(xnote::window::edge_executable(), options);
    }});

    /* The default browser, always the last one */
    candidates.push_back({xnote::window::Kind::Browser, "browser", []() {return true;}, [](const xnote::window::WindowOptions&) -> std::unique_ptr<xnote::window::IWindow> {return std::make_unique<xnote::window::Browser>();}});
    return candidates;
}
