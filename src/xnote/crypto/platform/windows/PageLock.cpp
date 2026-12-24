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
##  @file PageLock.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#include <windows.h> // xstyle: ignore CPP-INCLUDE-ORDER (before libutils, its _unused macro breaks winioctl.h)
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/crypto/SecureMemory.hpp"
#include <cstddef>

/* --------------------------------- pages -------------------------------- */

std::size_t xnote::crypto::memory::pageSize(void) noexcept
{
    static const std::size_t size = [] {
        SYSTEM_INFO info{};

        GetSystemInfo(&info);
        return info.dwPageSize > 0 ? static_cast<std::size_t>(info.dwPageSize) : static_cast<std::size_t>(4096);
    }();

    return size;
}

bool xnote::crypto::memory::lock(void* data, const std::size_t size) noexcept
{
    // No MADV_DONTDUMP: the error reporting dumps are turned off by hardening::hardenProcess
    if (!data || size == 0)
        return true;
    return VirtualLock(data, size) != 0;
}

void xnote::crypto::memory::unlock(void* data, const std::size_t size) noexcept
{
    if (data && size > 0)
        VirtualUnlock(data, size);
}
