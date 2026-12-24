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
##  @file Platform.hpp

File Description:
##  What the wizard asks to the system: one implementation per system in install/platform/<os>/
\**************************************************************/

#ifndef INSTALL_PLATFORM_H
    #define INSTALL_PLATFORM_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include "Targets.hpp"     // xnote::install::RemovableDrive
    #include <string_view>     // std::string_view
    #include <filesystem>      // std::filesystem::path
    #include <cstdio>          // std::FILE

namespace xnote::install { // namespace start
//----------------------------------------------------------------//
/* PROTOTYPE */

_cold _nodiscard std::string_view host_os(void); // "linux" or "windows": the os of the binaries that run here
_cold _nodiscard bool is_writable(const std::filesystem::path& path);
_cold void fill_space(const std::filesystem::path& path, xnote::install::RemovableDrive& drive); // free and total bytes, left when unknown
_cold _nodiscard std::FILE* open_new_file(const std::filesystem::path& path); // to write; Linux: exclusive, never through a link; nullptr: refused
_cold _nodiscard bool commit_file(std::FILE* file); // its content is on the disk (fsync / _commit)
_cold _nodiscard bool spawn_detached(const std::filesystem::path& program); // started in its folder, outliving this process, no stream
_cold _nodiscard bool is_under(const std::filesystem::path& path, const std::filesystem::path& root); // Targets.cpp

} // namespace end

#endif /* INSTALL_PLATFORM_H */
