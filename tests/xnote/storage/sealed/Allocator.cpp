/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file Allocator.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/Allocator.hpp"
#include <gtest/gtest.h>
#include <sqlite3.h>
#include <climits>
#include <cstdint>
#include <cstring>

namespace allocator = xnote::storage::sealed::allocator;

TEST(SealedAllocator, InstalledBeforeMain) {
    EXPECT_TRUE(allocator::isInstalled());
    EXPECT_NO_THROW(allocator::install()); // a second call does nothing
}

TEST(SealedAllocator, SqliteUsesIt) {
    void* block = sqlite3_malloc(40);
    const int size = block ? allocator::sizeOf(block) : 0; // read from the header of crypto::memory: garbage if SQLite used malloc

    ASSERT_NE(block, nullptr);
    EXPECT_TRUE(size == 40 || size == 48) << size; // 48 when SQLite asks xRoundup first (memory statistics on)
    sqlite3_free(block);
}

TEST(SealedAllocator, Adapters) {
    std::uint8_t* block = static_cast<std::uint8_t*>(allocator::allocate(100));

    ASSERT_NE(block, nullptr);
    EXPECT_EQ(allocator::sizeOf(block), 100);
    for (int i = 0; i < 100; ++i)
        EXPECT_EQ(block[i], 0);
    std::memset(block, 0xab, 100);
    block = static_cast<std::uint8_t*>(allocator::reallocate(block, 300));
    ASSERT_NE(block, nullptr);
    EXPECT_EQ(allocator::sizeOf(block), 300);
    EXPECT_EQ(block[99], 0xab);
    EXPECT_EQ(block[100], 0);
    allocator::release(block);
    allocator::release(nullptr);
}

TEST(SealedAllocator, RefusedSizes) {
    EXPECT_EQ(allocator::allocate(0), nullptr);
    EXPECT_EQ(allocator::allocate(-1), nullptr);
    EXPECT_EQ(allocator::sizeOf(nullptr), 0);
    EXPECT_EQ(allocator::roundup(1), 16);
    EXPECT_EQ(allocator::roundup(16), 16);
    EXPECT_EQ(allocator::roundup(17), 32);
    EXPECT_EQ(allocator::roundup(INT_MAX), INT_MAX);
    EXPECT_EQ(allocator::init(nullptr), SQLITE_OK);
}
