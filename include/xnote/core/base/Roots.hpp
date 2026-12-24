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
##  @file Roots.hpp

File Description:
##  Where the bases of the install live: the install folder the picker scans and creates in
\**************************************************************/

#ifndef ROOTS_H
    #define ROOTS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>       // _cold, _nodiscard
    #include "../CoreType.hpp"       // xnote::core::Options
    #include <x/app/paths/Paths.hpp> // x::app::executable_path
    #include <filesystem>            // std::filesystem::path
    #include <vector>                // std::vector

namespace xnote::core { // namespace start

//----------------------------------------------------------------//
/* FUNCTION */

// The folder of the running binary (empty when the system does not tell)
_cold _nodiscard inline std::filesystem::path program_folder(void) {return x::app::executable_path().parent_path();};

// The roots of the BaseCatalog, the first one is the install folder where new bases are created: --bases-dir, else the
// `bases` folder next to the binary when it exists (a portable install), else the user data folder (XDG_DATA_HOME/xnote/bases,
// ~/.local/share/xnote/bases, %LOCALAPPDATA%\xnote\bases). `program` is the folder of the binary (the tests give theirs)
_cold _nodiscard std::vector<std::filesystem::path> install_roots(const xnote::core::Options& options, const std::filesystem::path& program = xnote::core::program_folder());

} // namespace end

#endif /* ROOTS_H */
