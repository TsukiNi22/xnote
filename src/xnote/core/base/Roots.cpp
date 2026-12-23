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

#ifdef _WIN32
    #include <windows.h> // before libutils (its _unused macro breaks winioctl.h)
#endif
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/core/base/Roots.hpp"
#include <system_error>
#include <filesystem>
#include <cstdlib>
#include <vector>
#include <string>

/* ------------------------------- helpers ------------------------------- */

namespace {

// An environment variable, "" when unset
std::string variable(const char* name)
{
    const char* value = std::getenv(name);

    return value != nullptr ? value : "";
}

// The user data folder of xnote
std::filesystem::path data_folder(void)
{
    #ifdef _WIN32
        const std::string local = variable("LOCALAPPDATA");

        if (!local.empty()) return std::filesystem::path(local) / "xnote";
        return std::filesystem::path(variable("USERPROFILE")) / "AppData" / "Local" / "xnote";
    #else
        const std::string data = variable("XDG_DATA_HOME");

        if (!data.empty() && data.front() == '/') return std::filesystem::path(data) / "xnote";
        return std::filesystem::path(variable("HOME")) / ".local" / "share" / "xnote";
    #endif
}

} // namespace

/* ------------------------------- program, roots ------------------------------- */

std::filesystem::path xnote::core::program_folder(void)
{
    std::error_code error;
    #ifdef _WIN32
        wchar_t path[MAX_PATH] = {0};
        const DWORD size = GetModuleFileNameW(nullptr, path, MAX_PATH);

        if (size == 0 || size >= MAX_PATH) return {};
        return std::filesystem::path(path).parent_path();
    #else
        const std::filesystem::path path = std::filesystem::read_symlink("/proc/self/exe", error);

        return error ? std::filesystem::path() : path.parent_path();
    #endif
}

std::vector<std::filesystem::path> xnote::core::install_roots(const xnote::core::Options& options, const std::filesystem::path& program)
{
    std::error_code error;

    if (options.basesDir.has_value()) return {*options.basesDir};
    if (!program.empty() && std::filesystem::is_directory(program / "bases", error)) return {program / "bases"};
    return {data_folder() / "bases"};
}
