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
##  @file ProfileRoot.cpp

File Description:
##  Root of the RAM profiles (Linux)
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/Chromium.hpp"
#include <system_error>
#include <sys/stat.h>
#include <filesystem>
#include <unistd.h>
#include <cstdlib>

// A folder of this user: a directory we can write in
_nodiscard static bool usable(const std::filesystem::path& folder)
{
    std::error_code error;

    return !folder.empty() && std::filesystem::is_directory(folder, error) && access(folder.c_str(), W_OK | X_OK) == 0;
}

std::filesystem::path xnote::window::profile_root(const bool sensitive)
{
    // The runtime folder of the user is a tmpfs (0700) emptied at logout: first choice. /dev/shm is a tmpfs too: no disk on Linux, sensitive or not
    const char* runtime = std::getenv("XDG_RUNTIME_DIR");

    (void)sensitive;
    if (runtime != nullptr && usable(runtime)) return runtime;
    if (usable("/dev/shm")) return "/dev/shm";
    throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowProfileFailed, "no RAM folder: XDG_RUNTIME_DIR and /dev/shm are not usable");
}
