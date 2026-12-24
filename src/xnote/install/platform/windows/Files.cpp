/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Files.cpp

File Description:
##  Files of the wizard on Windows
\**************************************************************/

#include <windows.h> // xstyle: ignore CPP-INCLUDE-ORDER (windows.h before libutils, its _unused macro breaks winioctl.h)
#include <io.h>
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Platform.hpp"
#include <system_error>
#include <filesystem>
#include <cstdio>

std::string_view xnote::install::host_os(void) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return "windows";
}

bool xnote::install::is_writable(const std::filesystem::path& path)
{
    std::error_code error;
    const std::filesystem::file_status status = std::filesystem::status(path, error);

    return !error && (status.permissions() & std::filesystem::perms::owner_write) != std::filesystem::perms::none;
}

void xnote::install::fill_space(const std::filesystem::path& path, xnote::install::RemovableDrive& drive)
{
    ULARGE_INTEGER free = {};
    ULARGE_INTEGER total = {};

    if (GetDiskFreeSpaceExW(path.c_str(), &free, &total, nullptr)) {
        drive.freeBytes = free.QuadPart;
        drive.totalBytes = total.QuadPart;
    }
}

std::FILE* xnote::install::open_new_file(const std::filesystem::path& path) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return std::fopen(path.string().c_str(), "wb");
}

bool xnote::install::commit_file(std::FILE* file) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return _commit(_fileno(file)) == 0;
}
