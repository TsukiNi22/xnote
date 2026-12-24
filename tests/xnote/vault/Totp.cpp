/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Totp.cpp

File Description:
##  Tests of the TOTP codes: vectors of RFC 6238
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/SecureBuffer.hpp"
#include "xnote/vault/totp/Totp.hpp"
#include <gtest/gtest.h>
#include <cstdint>
#include <string>
#include <array>

namespace {

namespace totp = xnote::vault::totp;

struct Vector {
    std::int64_t time;
    const char* sha1;
    const char* sha256;
    const char* sha512;
};

// RFC 6238 appendix B: seeds "1234567890" repeated to 20, 32 and 64 bytes, 8 digits, 30 s
constexpr std::array<Vector, 6> VECTORS = {{
    {59, "94287082", "46119246", "90693936"},
    {1111111109, "07081804", "68084774", "25091201"},
    {1111111111, "14050471", "67062674", "99943326"},
    {1234567890, "89005924", "91819424", "93441116"},
    {2000000000, "69279037", "90698825", "38618901"},
    {20000000000, "65353130", "77737706", "47863826"},
}};
const std::string SEED_20 = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ";
const std::string SEED_32 = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZA";
const std::string SEED_64 = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNA";

std::string code_of(const std::string& seed, const std::int64_t time, const totp::Algorithm algorithm)
{
    const std::optional<xnote::crypto::SecureBuffer> key = totp::seed(seed);

    return key ? totp::code(*key, time, 8, 30, algorithm) : std::string();
}

} // namespace

TEST(VaultTotp, gives_the_codes_of_the_rfc)
{
    for (const Vector& vector: VECTORS) {
        EXPECT_EQ(code_of(SEED_20, vector.time, totp::Algorithm::Sha1), vector.sha1);
        EXPECT_EQ(code_of(SEED_32, vector.time, totp::Algorithm::Sha256), vector.sha256);
        EXPECT_EQ(code_of(SEED_64, vector.time, totp::Algorithm::Sha512), vector.sha512);
    }
}

TEST(VaultTotp, reads_base32_with_spaces_and_refuses_the_rest)
{
    const std::optional<xnote::crypto::SecureBuffer> spaced = totp::seed("gezd gnbv gy3t qojq gezd gnbv gy3t qojq ====");
    const std::optional<xnote::crypto::SecureBuffer> plain = totp::seed(SEED_20);

    ASSERT_TRUE(spaced && plain);
    EXPECT_TRUE(spaced->equals(*plain));
    EXPECT_FALSE(totp::seed(""));
    EXPECT_FALSE(totp::seed("not base32 !"));
    EXPECT_FALSE(totp::algorithm("MD5"));
}
