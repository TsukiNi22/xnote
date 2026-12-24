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
##  @file HandoffLock.cpp

File Description:
##  Handoff of the second launch on Windows: the private folder, the lock, the file
\**************************************************************/

#include <windows.h> // xstyle: ignore CPP-INCLUDE-ORDER (before libutils, its _unused macro breaks winioctl.h)
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/core/app/Handoff.hpp"
#include <system_error>
#include <cstdlib>
#include <string>

std::filesystem::path xnote::core::Handoff::runtimeFolder(void)
{
    const char* local = std::getenv("LOCALAPPDATA");

    return local != nullptr && local[0] != '\0' ? std::filesystem::path(local) / "xnote" / "run" : std::filesystem::path();
}

bool xnote::core::private_folder(const std::filesystem::path& folder)
{
    std::error_code error;

    // %LOCALAPPDATA% is private to the user by its ACL: the folder only has to be a real one
    std::filesystem::create_directories(folder, error);
    if (error) return false;
    return std::filesystem::is_directory(folder, error) && !std::filesystem::is_symlink(folder, error);
}

int xnote::core::lock_file(const std::filesystem::path& path, std::intptr_t& handle)
{
    // No sharing: a second open fails while the first process lives; the system closes the handle when it dies
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (file != INVALID_HANDLE_VALUE) {
        handle = reinterpret_cast<std::intptr_t>(file);
        return 0;
    }
    return GetLastError() == ERROR_SHARING_VIOLATION || GetLastError() == ERROR_ACCESS_DENIED ? 1 : -1;
}

void xnote::core::unlock_file(const std::intptr_t handle) noexcept // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    if (handle != -1) CloseHandle(reinterpret_cast<HANDLE>(handle));
}

bool xnote::core::private_file(const std::filesystem::path& path)
{
    std::error_code error;

    return std::filesystem::is_regular_file(path, error) && !std::filesystem::is_symlink(path, error);
}

void xnote::core::restrict_file(const std::filesystem::path& path) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    (void)path; // the ACL of the folder is the user's
}

std::string xnote::core::user_tag(void)
{
    return {};
}
