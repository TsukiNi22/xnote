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
##  @file Hardening.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/crypto/Hardening.hpp"
#include <sys/resource.h>
#include <sys/prctl.h>
#include <cstdint>
#include <limits>

/* ------------------------------- process ------------------------------- */

xnote::crypto::HardeningStatus xnote::crypto::hardening::hardenProcess(void) noexcept
{
    xnote::crypto::HardeningStatus status{};
    const rlimit no_core{0, 0};
    rlimit memlock{};

    status.coreDumpsOff = setrlimit(RLIMIT_CORE, &no_core) == 0;
    status.notDumpable = prctl(PR_SET_DUMPABLE, 0, 0, 0, 0) == 0;
    // Soft lock limit raised to the hard one: more SecureBuffer pages kept out of the swap
    if (getrlimit(RLIMIT_MEMLOCK, &memlock) == 0 && memlock.rlim_cur != memlock.rlim_max) {
        memlock.rlim_cur = memlock.rlim_max;
        setrlimit(RLIMIT_MEMLOCK, &memlock);
    }
    status.lockLimit = xnote::crypto::hardening::lockLimit();
    return status;
}

std::uint64_t xnote::crypto::hardening::lockLimit(void) noexcept
{
    rlimit memlock{};

    if (getrlimit(RLIMIT_MEMLOCK, &memlock) != 0) _unlikely
        return 0;
    if (memlock.rlim_cur == RLIM_INFINITY)
        return std::numeric_limits<std::uint64_t>::max();
    return static_cast<std::uint64_t>(memlock.rlim_cur);
}
