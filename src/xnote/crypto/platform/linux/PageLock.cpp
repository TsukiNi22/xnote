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

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/crypto/SecureMemory.hpp"
#include <sys/mman.h>
#include <unistd.h>
#include <cstdint>
#include <cstddef>

/* --------------------------------- pages -------------------------------- */

std::size_t xnote::crypto::memory::pageSize(void) noexcept
{
    static const std::size_t size = [] {
        const long page = sysconf(_SC_PAGESIZE);

        return page > 0 ? static_cast<std::size_t>(page) : static_cast<std::size_t>(4096);
    }();

    return size;
}

bool xnote::crypto::memory::lock(void* data, const std::size_t size) noexcept
{
    const std::size_t page = xnote::crypto::memory::pageSize();
    const std::uintptr_t start = reinterpret_cast<std::uintptr_t>(data) & ~(page - 1);
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(data) + size;

    if (!data || size == 0)
        return true;
    // Out of the core dumps even when the lock fails (lock limit)
    madvise(reinterpret_cast<void*>(start), end - start, MADV_DONTDUMP);
    return mlock(data, size) == 0;
}

void xnote::crypto::memory::unlock(void* data, const std::size_t size) noexcept
{
    if (data && size > 0)
        munlock(data, size);
}
