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
##  @file System.hpp

File Description:
##  What the triggers read from the system: suspended time, screen lock, device of a folder
\**************************************************************/

#ifndef SYSTEM_H
    #define SYSTEM_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include "GuardType.hpp"   // xnote::guard::Sources
    #include <filesystem>      // std::filesystem::path
    #include <optional>        // std::optional
    #include <cstdint>         // std::uint64_t
    #include <chrono>          // std::chrono::nanoseconds

namespace xnote::guard::system { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// One file per system (src/xnote/guard/linux, src/xnote/guard/windows); none of them throws
_hot _nodiscard std::chrono::nanoseconds suspended(void) noexcept; // Linux CLOCK_BOOTTIME - CLOCK_MONOTONIC, Windows GetTickCount64 - QueryUnbiasedInterruptTime
_hot _nodiscard std::optional<bool> screenLocked(void) noexcept; // Linux logind LockedHint (libsystemd by dlopen), Windows input desktop; none = unknown
_hot _nodiscard std::optional<std::uint64_t> device(const std::filesystem::path& folder) noexcept; // Linux st_dev, Windows volume serial; none = not a folder any more
_cold _nodiscard xnote::guard::Sources sources(void); // the steady clock and the three probes above

} // namespace end
#endif /* SYSTEM_H */
