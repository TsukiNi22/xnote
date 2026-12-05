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
##  @file Window.cpp

File Description:
##  Choice of the window backend: the chain and the options
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/Browser.hpp"
#include "xnote/window/Window.hpp"
#include <string_view>
#include <exception>
#include <string>
#include <memory>
#include <vector>

xnote::window::Choice xnote::window::parse_choice(const std::string_view text)
{
    if (text == "auto") return xnote::window::Choice::Auto;
    if (text == "webview") return xnote::window::Choice::Webview;
    if (text == "app") return xnote::window::Choice::App;
    if (text == "browser") return xnote::window::Choice::Browser;
    if (text == "none") return xnote::window::Choice::None;
    throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowInvalidChoice, "--window takes auto, webview, app, browser or none");
}

std::unique_ptr<xnote::window::IWindow> xnote::window::choose_window(const xnote::window::Choice choice, const xnote::window::WindowOptions& options, const std::vector<xnote::window::Candidate>& candidates)
{
    if (choice == xnote::window::Choice::None) return nullptr;

    const bool forced = choice != xnote::window::Choice::Auto;
    bool refused = false;
    std::exception_ptr lastError;

    for (int rank = 0; rank <= static_cast<int>(xnote::window::Kind::Browser); rank++) {
        const xnote::window::Kind kind = static_cast<xnote::window::Kind>(rank);

        if (forced && static_cast<int>(choice) - 1 != rank) continue; // Webview = 1 ... Browser = 3 in Choice, 0 ... 2 in Kind
        for (const xnote::window::Candidate& candidate: candidates) {
            if (candidate.kind != kind || !candidate.make) continue;
            if (candidate.available && !candidate.available()) continue;

            std::unique_ptr<xnote::window::IWindow> window;

            try {
                window = candidate.make(options);
            } catch (const utils::exception::IException&) { // this one cannot start here (no display, no library): the next one
                lastError = std::current_exception();
                continue;
            }
            if (window == nullptr) continue;
            if (options.sensitive && window->leavesTraces()) {
                refused = true; // never for a sensitive base
                continue;
            }
            return window;
        }
    }
    if (refused && forced) throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowSensitiveRefused, "this window leaves traces: not for a sensitive base");
    if (forced && lastError) std::rethrow_exception(lastError);
    if (forced) throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowNoBackend, "the window asked with --window is not available here");
    return nullptr;
}

std::unique_ptr<xnote::window::IWindow> xnote::window::make_window(const xnote::window::Choice choice, const xnote::window::WindowOptions& options)
{
    if (choice == xnote::window::Choice::None) return nullptr;
    return xnote::window::choose_window(choice, options, xnote::window::platform_candidates());
}
