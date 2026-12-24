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
##  Window backends of this system, webview first (Linux)
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/WebKitGtk.hpp"
#include "xnote/window/Chromium.hpp"
#include "xnote/window/Browser.hpp"
#include "xnote/window/Window.hpp"
#include <filesystem>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

// The Chromium-like browsers of Linux, in the order of preference
_nodiscard static std::filesystem::path find_chromium(void)
{
    const char* path = std::getenv("PATH");

    return xnote::window::find_executable({"chromium", "chromium-browser", "google-chrome", "google-chrome-stable", "brave-browser", "brave"}, path == nullptr ? "" : path);
}

char xnote::window::path_separator(void) noexcept // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return ':';
}

bool xnote::window::is_executable(const std::filesystem::file_status& status) noexcept // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return (status.permissions() & (std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec | std::filesystem::perms::others_exec)) != std::filesystem::perms::none;
}

std::vector<xnote::window::Candidate> xnote::window::platform_candidates(void)
{
    std::vector<xnote::window::Candidate> candidates;

    candidates.push_back({xnote::window::Kind::Webview, "webkitgtk", []() {return true;}, [](const xnote::window::WindowOptions& options) -> std::unique_ptr<xnote::window::IWindow> {return std::make_unique<xnote::window::WebKitGtk>(options);}});
    candidates.push_back({xnote::window::Kind::App, "chromium", []() {return !find_chromium().empty();}, [](const xnote::window::WindowOptions& options) -> std::unique_ptr<xnote::window::IWindow> {return std::make_unique<xnote::window::Chromium>(find_chromium(), options);}});
    candidates.push_back({xnote::window::Kind::Browser, "browser", []() {return true;}, [](const xnote::window::WindowOptions&) -> std::unique_ptr<xnote::window::IWindow> {return std::make_unique<xnote::window::Browser>();}});
    return candidates;
}
