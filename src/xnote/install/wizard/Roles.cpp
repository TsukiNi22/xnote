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
##  @file Roles.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Roles.hpp"
#include "xnote/install/Discovery.hpp"
#include <string_view>
#include <filesystem>
#include <optional>

namespace fs = std::filesystem;

/* ------------------------------- Roles ------------------------------- */

std::optional<std::filesystem::path> xnote::install::Roles::portableFolder(const xnote::install::RoleFacts& facts)
{
    std::error_code error;

    if (facts.basesDir.has_value()) return *facts.basesDir;
    if (!facts.program.empty() && fs::is_directory(facts.program / "bases", error)) return facts.program / "bases";
    return std::nullopt;
}

xnote::install::AppRole xnote::install::Roles::detect(const xnote::install::RoleFacts& facts, const xnote::install::IBaseOpener& opener)
{
    if (facts.serve) return xnote::install::AppRole::Serve;
    if (facts.baseGiven || facts.demo || facts.basesDir.has_value()) return xnote::install::AppRole::Launcher; // --bases-dir points the app at an install: its picker, even an empty one
    const std::optional<fs::path> folder = xnote::install::Roles::portableFolder(facts);

    if (!folder.has_value()) return xnote::install::AppRole::Main;
    const xnote::install::Discovery discovery(opener, {*folder}, 1);

    return discovery.scan().empty() ? xnote::install::AppRole::Main : xnote::install::AppRole::Launcher;
}

std::string_view xnote::install::Roles::name(const xnote::install::AppRole role)
{
    switch (role) {
        case xnote::install::AppRole::Launcher: return "launcher";
        case xnote::install::AppRole::Serve:    return "serve";
        default:                                return "main";
    }
}
