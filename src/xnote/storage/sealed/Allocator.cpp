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
##  @file Allocator.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/Allocator.hpp"
#include "xnote/storage/sealed/Allocator.hpp"
#include "xnote/crypto/SecureMemory.hpp"
#include <sqlite3.h>
#include <climits>
#include <cstddef>
#include <atomic>
#include <mutex>

namespace {

constexpr int ROUND = 16; // alignment of crypto::memory::allocate

std::atomic<bool> installed = false;

const sqlite3_mem_methods METHODS = {
    xnote::storage::sealed::allocator::allocate,
    xnote::storage::sealed::allocator::release,
    xnote::storage::sealed::allocator::reallocate,
    xnote::storage::sealed::allocator::sizeOf,
    xnote::storage::sealed::allocator::roundup,
    xnote::storage::sealed::allocator::init,
    xnote::storage::sealed::allocator::shutdown,
    nullptr,
};

// Before main: no SQLite call can come first (a later install() only checks it worked)
struct EarlyInstall {
    EarlyInstall(void) noexcept
    {
        try {
            xnote::storage::sealed::allocator::install();
        } catch (...) {} // install() throws again where a sealed base needs it
    }
};

const EarlyInstall early;

}

/* ------------------------------- install ------------------------------- */

void xnote::storage::sealed::allocator::install(void)
{
    static std::mutex lock;
    std::lock_guard guard(lock);

    if (installed.load()) return;
    if (sqlite3_config(SQLITE_CONFIG_MALLOC, &METHODS) != SQLITE_OK) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageAllocator, "SQLite was initialized before the zeroing allocator");
    if (sqlite3_config(SQLITE_CONFIG_LOOKASIDE, 0, 0) != SQLITE_OK) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageAllocator, "cannot turn the SQLite lookaside off");
    installed.store(true);
}

bool xnote::storage::sealed::allocator::isInstalled(void) noexcept // xstyle: ignore CPP-SINGLE-STATEMENT (the flag stays in the .cpp)
{
    return installed.load();
}

/* ------------------------------- adapters ------------------------------- */

void* xnote::storage::sealed::allocator::allocate(int size) noexcept
{
    if (size <= 0) _unlikely return nullptr;
    return xnote::crypto::memory::allocate(static_cast<std::size_t>(size));
}

void xnote::storage::sealed::allocator::release(void* block) noexcept // xstyle: ignore CPP-SINGLE-STATEMENT (sqlite3_mem_methods adapter beside the others)
{
    xnote::crypto::memory::release(block);
}

void* xnote::storage::sealed::allocator::reallocate(void* block, int size) noexcept
{
    if (size <= 0) _unlikely return nullptr;
    return xnote::crypto::memory::reallocate(block, static_cast<std::size_t>(size));
}

int xnote::storage::sealed::allocator::sizeOf(void* block) noexcept
{
    const std::size_t size = xnote::crypto::memory::sizeOf(block);

    return size > static_cast<std::size_t>(INT_MAX) ? INT_MAX : static_cast<int>(size);
}

int xnote::storage::sealed::allocator::roundup(int size) noexcept
{
    if (size <= 0 || size > INT_MAX - (ROUND - 1)) _unlikely return size;
    return (size + ROUND - 1) & ~(ROUND - 1);
}

int xnote::storage::sealed::allocator::init(void* data) noexcept
{
    (void)data;
    return SQLITE_OK;
}

void xnote::storage::sealed::allocator::shutdown(void* data) noexcept // xstyle: ignore CPP-SINGLE-STATEMENT (sqlite3_mem_methods adapter beside the others)
{
    (void)data;
}
