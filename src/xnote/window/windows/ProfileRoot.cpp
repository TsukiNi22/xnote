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
##  Root of the profile folders of a Chromium-like window (Windows): the temp folder, a disk, so never for a sensitive base
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/Chromium.hpp"
#include <system_error>
#include <filesystem>

std::filesystem::path xnote::window::profile_root(const bool sensitive)
{
    if (sensitive) _unlikely // Windows has no tmpfs: the temp folder is on the disk, and a deleted file can be recovered
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowProfileRefused, "the temp folder is on disk: not for a sensitive base");

    std::error_code error;
    const std::filesystem::path root = std::filesystem::temp_directory_path(error);

    if (error || root.empty() || !std::filesystem::is_directory(root, error)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowProfileFailed, "no usable temp folder");
    return root;
}
