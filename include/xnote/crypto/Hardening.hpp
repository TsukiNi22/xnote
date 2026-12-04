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
##  @file Hardening.hpp

File Description:
##  Process hardening of a sensitive base: no core dump, no error report, lock limit
\**************************************************************/

#ifndef HARDENING_H
    #define HARDENING_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>             // _cold, _nodiscard
    #include "CryptoType.hpp"              // xnote::crypto::HardeningStatus
    #include <cstdint>                     // std::uint64_t

namespace xnote::crypto::hardening { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// Process hardening of a sensitive base, best effort (never throws): core dumps off (RLIMIT_CORE, PR_SET_DUMPABLE),
// Windows error reporting dumps and dialogs off, soft lock limit raised to the hard one (more SecureBuffer pages locked)
_cold xnote::crypto::HardeningStatus hardenProcess(void) noexcept;
_cold _nodiscard std::uint64_t lockLimit(void) noexcept; // bytes the process may lock, UINT64_MAX = no limit

} // namespace end
#endif /* HARDENING_H */
