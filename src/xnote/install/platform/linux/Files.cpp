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
##  Files of the wizard on Linux
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Platform.hpp"
#include <sys/statvfs.h>
#include <filesystem>
#include <unistd.h>
#include <cstdint>
#include <cstdio>

std::string_view xnote::install::host_os(void) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return "linux";
}

bool xnote::install::is_writable(const std::filesystem::path& path) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return ::access(path.c_str(), W_OK) == 0;
}

void xnote::install::fill_space(const std::filesystem::path& path, xnote::install::RemovableDrive& drive)
{
    struct statvfs info = {};

    if (::statvfs(path.c_str(), &info) == 0) {
        drive.freeBytes = static_cast<std::uint64_t>(info.f_bavail) * info.f_frsize;
        drive.totalBytes = static_cast<std::uint64_t>(info.f_blocks) * info.f_frsize;
    }
}

std::FILE* xnote::install::open_new_file(const std::filesystem::path& path) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return std::fopen(path.c_str(), "wbx"); // exclusive: never through a link
}

bool xnote::install::commit_file(std::FILE* file) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return ::fsync(::fileno(file)) == 0;
}
