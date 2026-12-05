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
#include <utils/utils.hpp>
#include "xnote/crypto/SecureMemory.hpp"
#include <openssl/crypto.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cstddef>
#include <limits>

/* ------------------------------- helpers ------------------------------- */

namespace {

constexpr std::size_t HEADER_SIZE = 16; // size of the block before it, keeps the 16 bytes alignment

std::size_t& stored_size(void* block) noexcept
{
    return *reinterpret_cast<std::size_t*>(static_cast<unsigned char*>(block) - HEADER_SIZE);
}

}

/* -------------------------------- bytes -------------------------------- */

void xnote::crypto::memory::wipe(void* data, const std::size_t size) noexcept
{
    if (data && size > 0)
        OPENSSL_cleanse(data, size);
}

bool xnote::crypto::memory::equal(const void* a, const void* b, const std::size_t size) noexcept
{
    if (size == 0)
        return true;
    return CRYPTO_memcmp(a, b, size) == 0;
}

/* ------------------------------ allocator ------------------------------ */

void* xnote::crypto::memory::allocate(const std::size_t size) noexcept
{
    unsigned char* raw = nullptr;

    if (size > std::numeric_limits<std::size_t>::max() - HEADER_SIZE) _unlikely
        return nullptr;
    raw = static_cast<unsigned char*>(std::calloc(1, size + HEADER_SIZE));
    if (!raw) _unlikely
        return nullptr;
    stored_size(raw + HEADER_SIZE) = size;
    return raw + HEADER_SIZE;
}

void xnote::crypto::memory::release(void* block) noexcept
{
    unsigned char* raw = nullptr;

    if (!block)
        return;
    raw = static_cast<unsigned char*>(block) - HEADER_SIZE;
    OPENSSL_cleanse(raw, stored_size(block) + HEADER_SIZE);
    std::free(raw);
}

void* xnote::crypto::memory::reallocate(void* block, const std::size_t size) noexcept
{
    void* fresh = nullptr;

    if (!block)
        return xnote::crypto::memory::allocate(size);
    fresh = xnote::crypto::memory::allocate(size);
    if (!fresh) _unlikely
        return nullptr;
    std::memcpy(fresh, block, std::min(size, stored_size(block)));
    xnote::crypto::memory::release(block);
    return fresh;
}

std::size_t xnote::crypto::memory::sizeOf(const void* block) noexcept
{
    if (!block)
        return 0;
    return stored_size(const_cast<void*>(block));
}
