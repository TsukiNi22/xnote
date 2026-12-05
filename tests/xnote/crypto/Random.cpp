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
##  @file Random.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/CryptoFixture.hpp"
#include "xnote/crypto/Random.hpp"
#include <gtest/gtest.h>
#include <cstdint>
#include <vector>
#include <array>

using utils::exception::ExternalCode;
using tests::crypto::expectCode;
namespace crypto_random = xnote::crypto::random;

/* -------------------------------- random ------------------------------- */

TEST(RandomTest, FillChangesTheBytes) {
    std::array<std::uint8_t, 32> a{};
    std::array<std::uint8_t, 32> b{};

    crypto_random::fill(a);
    crypto_random::fill(b);
    EXPECT_NE(a, b);
    EXPECT_NE(a, (std::array<std::uint8_t, 32>{}));
    crypto_random::fill({}); // nothing
}

TEST(RandomTest, SecretAndBytesHaveTheSize) {
    const xnote::crypto::SecureBuffer key = crypto_random::secret(32);
    const std::vector<std::uint8_t> nonce = crypto_random::bytes(12);

    EXPECT_EQ(key.size(), 32u);
    EXPECT_EQ(nonce.size(), 12u);
    EXPECT_FALSE(key.equals(crypto_random::secret(32)));
    EXPECT_TRUE(crypto_random::secret(0).empty());
    EXPECT_TRUE(crypto_random::bytes(0).empty());
}

TEST(RandomTest, UniformStaysInTheBound) {
    std::array<int, 6> seen{};

    for (int i = 0; i < 600; i++) {
        const std::uint64_t value = crypto_random::uniform(6);

        ASSERT_LT(value, 6u);
        seen[value]++;
    }
    for (const int count: seen)
        EXPECT_GT(count, 30); // 100 expected each, 30 is far out of any fair draw
    EXPECT_EQ(crypto_random::uniform(1), 0u);
    EXPECT_LT(crypto_random::uniform(UINT64_MAX), UINT64_MAX);
}

TEST(RandomTest, UniformOfZero) {
    expectCode([] {(void)crypto_random::uniform(0);}, ExternalCode::CryptoInvalidSize);
}
