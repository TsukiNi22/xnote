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
##  @file SecureMemory.hpp

File Description:
##  Raw secure memory: wipe, constant time compare, page locking, zeroing allocator
\**************************************************************/

#ifndef SECUREMEMORY_H
    #define SECUREMEMORY_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _cold, _nodiscard
    #include <cstddef>         // std::size_t

namespace xnote::crypto::memory { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

/* bytes */
_hot void wipe(void* data, const std::size_t size) noexcept; // zeroed by OPENSSL_cleanse (never elided)
_hot _nodiscard bool equal(const void* a, const void* b, const std::size_t size) noexcept; // constant time (CRYPTO_memcmp)

/* pages */
_cold _nodiscard bool lock(void* data, const std::size_t size) noexcept; // mlock / VirtualLock + MADV_DONTDUMP, false when the lock limit is reached
_cold void unlock(void* data, const std::size_t size) noexcept; // munlock / VirtualUnlock (the bytes are not wiped)
_cold _nodiscard std::size_t pageSize(void) noexcept;

/* zeroing allocator (SQLite: SQLITE_CONFIG_MALLOC, wired by the storage) */
_hot _nodiscard void* allocate(const std::size_t size) noexcept; // zeroed block aligned on 16 bytes, its size kept before it, nullptr when out of memory
_hot void release(void* block) noexcept; // wiped then freed (nullptr: nothing)
_hot _nodiscard void* reallocate(void* block, const std::size_t size) noexcept; // new block, the old one wiped and freed; nullptr = failure (block untouched)
_hot _nodiscard std::size_t sizeOf(const void* block) noexcept; // size asked at allocate / reallocate (nullptr: 0)

} // namespace end
#endif /* SECUREMEMORY_H */
