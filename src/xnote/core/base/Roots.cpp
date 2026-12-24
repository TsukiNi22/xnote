/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file Roots.cpp

File Description:
##  Where the bases of the install live: the install folder the picker scans and creates in
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/core/base/Roots.hpp"
#include <x/app/paths/Paths.hpp>
#include <system_error>
#include <filesystem>
#include <vector>
#include <string>

/* ------------------------------- program, roots ------------------------------- */

std::vector<std::filesystem::path> xnote::core::install_roots(const xnote::core::Options& options, const std::filesystem::path& program)
{
    std::error_code error;

    if (options.basesDir.has_value()) return {*options.basesDir};
    if (!program.empty() && std::filesystem::is_directory(program / "bases", error)) return {program / "bases"};
    return {x::app::Paths("xnote").data() / "bases"};
}
