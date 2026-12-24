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

#include <windows.h> // xstyle: ignore CPP-INCLUDE-ORDER (before libutils, its _unused macro breaks winioctl.h)
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/crypto/Hardening.hpp"
#include <cstdint>

/* ------------------------------- helpers ------------------------------- */

namespace {

constexpr SIZE_T WORKING_SET_MIN = 64ull * 1024 * 1024; // VirtualLock holds at most the minimum working set: the keys, the passphrases and a sensitive base of a notes app (a bigger one stays unlocked, isLocked tells it)
constexpr SIZE_T WORKING_SET_MAX = 1024ull * 1024 * 1024;

// A crash ends the process at once: Windows error reporting never gets it, so no dump of the memory is written
LONG WINAPI terminate_on_crash(EXCEPTION_POINTERS* info)
{
    (void)info;
    TerminateProcess(GetCurrentProcess(), 3);
    return EXCEPTION_EXECUTE_HANDLER;
}

}

/* ------------------------------- process ------------------------------- */

xnote::crypto::HardeningStatus xnote::crypto::hardening::hardenProcess(void) noexcept
{
    xnote::crypto::HardeningStatus status{};
    SIZE_T minimum = 0;
    SIZE_T maximum = 0;

    SetUnhandledExceptionFilter(terminate_on_crash);
    status.coreDumpsOff = true;
    SetErrorMode(SetErrorMode(0) | SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    status.errorReportingOff = true;
    if (GetProcessWorkingSetSize(GetCurrentProcess(), &minimum, &maximum) && minimum < WORKING_SET_MIN) // a refusal is not fatal: the locks then stay under the system limit, lockLimit tells it
        (void)SetProcessWorkingSetSizeEx(GetCurrentProcess(), WORKING_SET_MIN, maximum > WORKING_SET_MAX ? maximum : WORKING_SET_MAX, QUOTA_LIMITS_HARDWS_MIN_DISABLE | QUOTA_LIMITS_HARDWS_MAX_DISABLE);
    status.lockLimit = xnote::crypto::hardening::lockLimit();
    return status;
}

std::uint64_t xnote::crypto::hardening::lockLimit(void) noexcept
{
    SIZE_T minimum = 0;
    SIZE_T maximum = 0;

    if (!GetProcessWorkingSetSize(GetCurrentProcess(), &minimum, &maximum)) _unlikely
        return 0;
    return static_cast<std::uint64_t>(minimum);
}
