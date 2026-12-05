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
##  Window backends of this system, webview first (Windows (task 3.B))
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/Window.hpp"
#include "xnote/window/Browser.hpp"
#include <memory>
#include <vector>

std::vector<xnote::window::Candidate> xnote::window::platform_candidates(void)
{
    std::vector<xnote::window::Candidate> candidates;

    /* Phase 2: the webview, then the Chromium-like --app, then the browser (always last) */
    candidates.push_back({xnote::window::Kind::Browser, "browser", []() {return true;}, [](const xnote::window::WindowOptions&) -> std::unique_ptr<xnote::window::IWindow> {return std::make_unique<xnote::window::Browser>();}});
    return candidates;
}
