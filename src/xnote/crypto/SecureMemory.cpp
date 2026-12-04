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
##  @file SecureMemory.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/SecureMemory.hpp"
#include <cstddef>

void xnote::crypto::memory::wipe(void* data, const std::size_t size) noexcept
{
    /* Nothing */
}

bool xnote::crypto::memory::equal(const void* a, const void* b, const std::size_t size) noexcept
{
    /* Nothing */
    return {};
}

bool xnote::crypto::memory::lock(void* data, const std::size_t size) noexcept
{
    /* Nothing */
    return {};
}

void xnote::crypto::memory::unlock(void* data, const std::size_t size) noexcept
{
    /* Nothing */
}

std::size_t xnote::crypto::memory::pageSize(void) noexcept
{
    /* Nothing */
    return {};
}

void* xnote::crypto::memory::allocate(const std::size_t size) noexcept
{
    /* Nothing */
    return {};
}

void xnote::crypto::memory::release(void* block) noexcept
{
    /* Nothing */
}

void* xnote::crypto::memory::reallocate(void* block, const std::size_t size) noexcept
{
    /* Nothing */
    return {};
}

std::size_t xnote::crypto::memory::sizeOf(const void* block) noexcept
{
    /* Nothing */
    return {};
}
