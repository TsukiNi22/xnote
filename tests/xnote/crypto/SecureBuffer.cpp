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
##  @file SecureBuffer.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/CryptoFixture.hpp"
#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/crypto/SecureBuffer.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

using xnote::crypto::SecureBuffer;
namespace memory = xnote::crypto::memory;

/* ------------------------------- helpers ------------------------------- */

namespace {

bool all_zero(const std::uint8_t* data, const std::size_t size)
{
    return std::all_of(data, data + size, [](const std::uint8_t byte) {return byte == 0;});
}

SecureBuffer counting(const std::size_t size)
{
    SecureBuffer buffer(size);

    for (std::size_t i = 0; i < size; i++)
        buffer[i] = static_cast<std::uint8_t>(i * 7 + 1);
    return buffer;
}

}

/* ---------------------------- SecureBuffer ----------------------------- */

TEST(SecureBufferTest, DefaultIsEmpty) {
    const SecureBuffer buffer;

    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(buffer.size(), 0u);
    EXPECT_EQ(buffer.capacity(), 0u);
    EXPECT_EQ(buffer.data(), nullptr);
    EXPECT_FALSE(buffer.isLocked());
    EXPECT_TRUE(buffer.span().empty());
}

TEST(SecureBufferTest, SizedIsZeroedOnWholePages) {
    const SecureBuffer buffer(100);
    const std::size_t page = memory::pageSize();

    ASSERT_EQ(buffer.size(), 100u);
    EXPECT_TRUE(all_zero(buffer.data(), buffer.size()));
    EXPECT_EQ(buffer.capacity() % page, 0u);
    EXPECT_GE(buffer.capacity(), 100u);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(buffer.data()) % page, 0u);
    EXPECT_EQ(buffer.end() - buffer.begin(), 100);
}

TEST(SecureBufferTest, SmallBufferIsLocked) {
    const SecureBuffer buffer(32);

    // One page fits in every usual lock limit (64 KiB in containers, 8 MiB on desktops)
    EXPECT_TRUE(buffer.isLocked());
}

TEST(SecureBufferTest, GrowKeepsTheBytes) {
    SecureBuffer buffer = counting(50);
    const SecureBuffer copy = buffer.clone();

    buffer.resize(3 * 1024 * 1024);
    ASSERT_EQ(buffer.size(), 3u * 1024 * 1024);
    EXPECT_TRUE(std::equal(copy.begin(), copy.end(), buffer.begin()));
    EXPECT_TRUE(all_zero(buffer.data() + 50, buffer.size() - 50));
}

TEST(SecureBufferTest, ShrinkWipesTheTail) {
    SecureBuffer buffer = counting(64);
    const std::uint8_t* data = buffer.data();

    buffer.resize(10);
    EXPECT_EQ(buffer.size(), 10u);
    EXPECT_EQ(buffer.data(), data);
    buffer.resize(64); // inside the capacity: the old tail must read as zeros
    EXPECT_EQ(buffer.data(), data);
    EXPECT_EQ(buffer[9], static_cast<std::uint8_t>(9 * 7 + 1));
    EXPECT_TRUE(all_zero(buffer.data() + 10, 54));
}

TEST(SecureBufferTest, ReserveKeepsSizeAndBytes) {
    SecureBuffer buffer = counting(20);

    buffer.reserve(10 * memory::pageSize());
    EXPECT_EQ(buffer.size(), 20u);
    EXPECT_GE(buffer.capacity(), 10 * memory::pageSize());
    EXPECT_EQ(buffer[19], static_cast<std::uint8_t>(19 * 7 + 1));
    buffer.reserve(1); // smaller: nothing
    EXPECT_GE(buffer.capacity(), 10 * memory::pageSize());
}

TEST(SecureBufferTest, AppendGrowsAndKeepsOrder) {
    SecureBuffer buffer;
    std::vector<std::uint8_t> expected;

    for (std::size_t i = 0; i < 3000; i++) {
        const std::uint8_t piece[3] = {static_cast<std::uint8_t>(i), static_cast<std::uint8_t>(i >> 8), 0xA5};

        buffer.append(piece);
        expected.insert(expected.end(), piece, piece + 3);
    }
    EXPECT_EQ(tests::crypto::bytes(buffer), expected);
    buffer.append({}); // nothing
    EXPECT_EQ(buffer.size(), expected.size());
}

TEST(SecureBufferTest, AppendItself) {
    SecureBuffer buffer = counting(memory::pageSize());
    const std::vector<std::uint8_t> first = tests::crypto::bytes(buffer);

    buffer.append(buffer.span()); // past the capacity: new pages, the source read before the free
    ASSERT_EQ(buffer.size(), 2 * first.size());
    EXPECT_TRUE(std::equal(first.begin(), first.end(), buffer.begin()));
    EXPECT_TRUE(std::equal(first.begin(), first.end(), buffer.begin() + static_cast<std::ptrdiff_t>(first.size())));
}

TEST(SecureBufferTest, WipeKeepsTheSize) {
    SecureBuffer buffer = counting(40);

    buffer.wipe();
    EXPECT_EQ(buffer.size(), 40u);
    EXPECT_TRUE(all_zero(buffer.data(), 40));
}

TEST(SecureBufferTest, ClearFrees) {
    SecureBuffer buffer = counting(40);

    buffer.clear();
    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(buffer.data(), nullptr);
    EXPECT_EQ(buffer.capacity(), 0u);
    buffer.clear(); // twice: nothing
    buffer.resize(5); // usable again
    EXPECT_TRUE(all_zero(buffer.data(), 5));
}

TEST(SecureBufferTest, CloneIsIndependent) {
    SecureBuffer buffer = counting(33);
    const SecureBuffer copy = buffer.clone();

    EXPECT_NE(copy.data(), buffer.data());
    EXPECT_TRUE(copy.equals(buffer));
    buffer[0] ^= 0xFF;
    EXPECT_FALSE(copy.equals(buffer));
    EXPECT_TRUE(SecureBuffer().clone().empty());
}

TEST(SecureBufferTest, EqualsComparesSizeThenBytes) {
    const std::uint8_t raw[4] = {1, 2, 3, 4};
    const SecureBuffer a = SecureBuffer::from(raw);
    const SecureBuffer b = SecureBuffer::from(raw);
    const SecureBuffer shorter = SecureBuffer::from(std::span<const std::uint8_t>(raw, 3));

    EXPECT_TRUE(a.equals(b));
    EXPECT_FALSE(a.equals(shorter));
    EXPECT_TRUE(SecureBuffer().equals(SecureBuffer()));
}

TEST(SecureBufferTest, MoveLeavesTheSourceEmpty) {
    SecureBuffer buffer = counting(16);
    const std::uint8_t* data = buffer.data();
    SecureBuffer moved(std::move(buffer));
    SecureBuffer assigned = counting(8);
    SecureBuffer& same = assigned;

    EXPECT_EQ(moved.data(), data);
    EXPECT_EQ(moved.size(), 16u);
    EXPECT_EQ(buffer.data(), nullptr); // NOLINT: the state after a move is part of the contract
    EXPECT_EQ(buffer.size(), 0u);
    assigned = std::move(moved);
    EXPECT_EQ(assigned.data(), data);
    EXPECT_EQ(assigned.size(), 16u);
    EXPECT_TRUE(moved.empty());
    assigned = std::move(same); // self move: kept
    EXPECT_EQ(assigned.size(), 16u);
}

/* -------------------------------- memory ------------------------------- */

TEST(SecureMemoryTest, WipeAndEqual) {
    std::uint8_t a[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    std::uint8_t b[8] = {1, 2, 3, 4, 5, 6, 7, 8};

    EXPECT_TRUE(memory::equal(a, b, 8));
    b[7] = 0;
    EXPECT_FALSE(memory::equal(a, b, 8));
    EXPECT_TRUE(memory::equal(a, b, 0));
    memory::wipe(a, 8);
    EXPECT_TRUE(all_zero(a, 8));
    memory::wipe(nullptr, 8); // nothing
}

TEST(SecureMemoryTest, LockAndUnlock) {
    SecureBuffer buffer(1);

    EXPECT_TRUE(memory::lock(nullptr, 0));
    EXPECT_GE(memory::pageSize(), 4096u);
    memory::unlock(buffer.data(), buffer.capacity());
    EXPECT_TRUE(memory::lock(buffer.data(), buffer.capacity()));
}

TEST(SecureMemoryTest, AllocatorKeepsTheSize) {
    void* block = memory::allocate(100);

    ASSERT_NE(block, nullptr);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(block) % 16, 0u);
    EXPECT_EQ(memory::sizeOf(block), 100u);
    EXPECT_TRUE(all_zero(static_cast<std::uint8_t*>(block), 100));
    std::memset(block, 0x5A, 100);
    block = memory::reallocate(block, 300);
    ASSERT_NE(block, nullptr);
    EXPECT_EQ(memory::sizeOf(block), 300u);
    EXPECT_TRUE(std::all_of(static_cast<std::uint8_t*>(block), static_cast<std::uint8_t*>(block) + 100, [](const std::uint8_t byte) {return byte == 0x5A;}));
    EXPECT_TRUE(all_zero(static_cast<std::uint8_t*>(block) + 100, 200));
    block = memory::reallocate(block, 10);
    ASSERT_NE(block, nullptr);
    EXPECT_EQ(memory::sizeOf(block), 10u);
    memory::release(block);
}

TEST(SecureMemoryTest, AllocatorEdges) {
    void* block = memory::reallocate(nullptr, 24);

    EXPECT_EQ(memory::sizeOf(nullptr), 0u);
    memory::release(nullptr);
    ASSERT_NE(block, nullptr);
    EXPECT_EQ(memory::sizeOf(block), 24u);
    memory::release(block);
    block = memory::allocate(0);
    ASSERT_NE(block, nullptr);
    EXPECT_EQ(memory::sizeOf(block), 0u);
    memory::release(block);
    EXPECT_EQ(memory::allocate(static_cast<std::size_t>(-1)), nullptr);
}
