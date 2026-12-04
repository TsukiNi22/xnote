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
##  @file Allocator.hpp

File Description:
##  Zeroing SQLite allocator (SQLITE_CONFIG_MALLOC)
\**************************************************************/

#ifndef ALLOCATOR_H
    #define ALLOCATOR_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard

namespace xnote::storage::sealed::allocator { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

/* install */
_cold void install(void); // once per process, before the first SQLite call: the adapters below and no lookaside (StorageAllocator)
_cold _nodiscard bool isInstalled(void) noexcept;
/* adapters of sqlite3_mem_methods over crypto::memory (every freed or moved block wiped) */
_hot _nodiscard void* allocate(int size) noexcept; // xMalloc: nullptr for size <= 0 or out of memory
_hot void release(void* block) noexcept; // xFree
_hot _nodiscard void* reallocate(void* block, int size) noexcept; // xRealloc: the old block wiped and freed, nullptr = failure (block untouched)
_hot _nodiscard int sizeOf(void* block) noexcept; // xSize
_hot _nodiscard int roundup(int size) noexcept; // xRoundup: next multiple of 16, size itself when it would overflow
_cold _nodiscard int init(void* data) noexcept; // xInit: nothing to set up, SQLITE_OK
_cold void shutdown(void* data) noexcept; // xShutdown: nothing to free

} // namespace end

#endif /* ALLOCATOR_H */
