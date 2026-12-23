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
##  @file Front.cpp

File Description:
##  What the user sees: the sensitive flag of the window chain, the kind of window and the front-end of the run
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/install/Levels.hpp"
#include "xnote/core/app/Front.hpp"
#include <string_view>
#include <algorithm>

bool xnote::core::window_sensitive(const xnote::install::AppRole role, const std::vector<xnote::install::BaseEntry>& entries, const bool sealedGiven, const bool openHeld)
{
    if (role == xnote::install::AppRole::Main) return false;
    if (role == xnote::install::AppRole::Serve || sealedGiven) return true;
    if (entries.empty()) return !openHeld;
    return std::any_of(entries.begin(), entries.end(), [](const xnote::install::BaseEntry& entry) {
        return entry.level != XNOTE_LEVEL_OPEN || entry.kind != "open" || entry.mode.empty() || entry.refused; // unknown, not readable: counted as sensitive
    });
}

std::string xnote::core::window_kind(const std::string_view name)
{
    if (name.empty()) return "none";
    if (name.starts_with("webkitgtk") || name.starts_with("webview")) return "webview";
    if (name == "browser") return "browser";
    return "app"; // chromium, chrome, brave, edge: the --app window
}

xnote::core::Front xnote::core::pick_front(const xnote::core::Role role, const bool noWindow, const std::string_view choice, const bool backend, const bool terminal)
{
    if (role == xnote::core::Role::Tty) return xnote::core::Front::Terminal;
    if (role == xnote::core::Role::Serve || noWindow || choice == "none") return xnote::core::Front::Address;
    if (backend) return xnote::core::Front::Window;
    return terminal ? xnote::core::Front::Terminal : xnote::core::Front::Address;
}
