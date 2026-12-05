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
##  @file Kdf.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/CryptoFixture.hpp"
#include "xnote/crypto/CryptoType.hpp"
#include "xnote/crypto/Kdf.hpp"
#include <gtest/gtest.h>
#include <cstdint>
#include <string>
#include <vector>

using utils::exception::ExternalCode;
using xnote::crypto::Argon2Params;
using xnote::crypto::SecureBuffer;
using tests::crypto::expectCode;
using tests::crypto::hex;
namespace kdf = xnote::crypto::kdf;

/* ------------------------------- helpers ------------------------------- */

namespace {

const std::vector<std::uint8_t> SALT = {'s', 'a', 'l', 't', '.', 'e', 'x', 'a', 'm', 'p', 'l', 'e', '.', 'o', 'r', 'g'};

SecureBuffer passphrase(const std::string& text)
{
    return SecureBuffer::from(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
}

}

/* ------------------------------- Argon2id ------------------------------ */

TEST(KdfTest, Rfc9106Vector) {
    const std::vector<tests::crypto::Vector> vectors = tests::crypto::load("argon2id_rfc9106.txt");

    ASSERT_EQ(vectors.size(), 1u);
    const tests::crypto::Vector& v = vectors[0];
    const Argon2Params params{static_cast<std::uint32_t>(std::stoul(v.at("Memory"))), static_cast<std::uint32_t>(std::stoul(v.at("Passes"))), static_cast<std::uint32_t>(std::stoul(v.at("Lanes")))};
    const SecureBuffer tag = kdf::argon2id(tests::crypto::secret(v.at("Password")), hex(v.at("Salt")), params, 32, hex(v.at("Secret")), hex(v.at("Ad")));

    EXPECT_EQ(tests::crypto::bytes(tag), hex(v.at("Tag")));
}

TEST(KdfTest, DefaultCostIsDeterministic) {
    const Argon2Params params;
    const SecureBuffer a = kdf::argon2id(passphrase("correct horse example"), SALT);
    const SecureBuffer b = kdf::argon2id(passphrase("correct horse example"), SALT, params);

    EXPECT_EQ(params.memory, 64u * 1024);
    EXPECT_EQ(params.iterations, 3u);
    EXPECT_EQ(params.lanes, 4u);
    EXPECT_EQ(a.size(), xnote::crypto::KEY_SIZE);
    EXPECT_TRUE(a.equals(b));
}

TEST(KdfTest, InputsChangeTheKey) {
    const Argon2Params cheap{64, 1, 1};
    const SecureBuffer key = kdf::argon2id(passphrase("example one"), SALT, cheap);
    std::vector<std::uint8_t> salt = SALT;

    salt[0] ^= 1;
    EXPECT_FALSE(key.equals(kdf::argon2id(passphrase("example two"), SALT, cheap)));
    EXPECT_FALSE(key.equals(kdf::argon2id(passphrase("example one"), salt, cheap)));
    EXPECT_FALSE(key.equals(kdf::argon2id(passphrase("example one"), SALT, {128, 1, 1})));
    EXPECT_EQ(kdf::argon2id(SecureBuffer(), SALT, cheap, 64).size(), 64u); // empty passphrase allowed
}

TEST(KdfTest, ParameterLimits) {
    kdf::check({8, 1, 1});
    kdf::check({xnote::crypto::ARGON2_MEMORY_MAX, xnote::crypto::ARGON2_ITERATIONS_MAX, xnote::crypto::ARGON2_LANES_MAX});
    expectCode([] {kdf::check({64, 1, 0});}, ExternalCode::CryptoInvalidParameters);
    expectCode([] {kdf::check({64, 0, 1});}, ExternalCode::CryptoInvalidParameters);
    expectCode([] {kdf::check({31, 1, 4});}, ExternalCode::CryptoInvalidParameters);
    expectCode([] {kdf::check({xnote::crypto::ARGON2_MEMORY_MAX + 1, 1, 1});}, ExternalCode::CryptoInvalidParameters);
    expectCode([] {kdf::check({64, xnote::crypto::ARGON2_ITERATIONS_MAX + 1, 1});}, ExternalCode::CryptoInvalidParameters);
    expectCode([] {kdf::check({8 * 65, 1, xnote::crypto::ARGON2_LANES_MAX + 1});}, ExternalCode::CryptoInvalidParameters);
}

TEST(KdfTest, Argon2Refusals) {
    const Argon2Params cheap{64, 1, 1};

    expectCode([&] {(void)kdf::argon2id(passphrase("example"), std::span(SALT).first(7), cheap);}, ExternalCode::CryptoInvalidParameters);
    expectCode([&] {(void)kdf::argon2id(passphrase("example"), SALT, cheap, 3);}, ExternalCode::CryptoInvalidSize);
    expectCode([&] {(void)kdf::argon2id(passphrase("example"), SALT, {64, 0, 1});}, ExternalCode::CryptoInvalidParameters);
}

/* --------------------------------- HKDF -------------------------------- */

TEST(KdfTest, Rfc5869Vectors) {
    const std::vector<tests::crypto::Vector> vectors = tests::crypto::load("hkdf_rfc5869.txt");

    ASSERT_EQ(vectors.size(), 3u);
    for (const tests::crypto::Vector& v: vectors) {
        const SecureBuffer okm = kdf::hkdf(tests::crypto::secret(v.at("IKM")), hex(v.at("Salt")), hex(v.at("Info")), std::stoul(v.at("L")), xnote::crypto::Digest::Sha256);

        EXPECT_EQ(tests::crypto::bytes(okm), hex(v.at("OKM"))) << "Case " << v.at("Case");
    }
}

TEST(KdfTest, WycheproofSha512Vectors) {
    const std::vector<tests::crypto::Vector> vectors = tests::crypto::load("hkdf_sha512_wycheproof.txt");

    ASSERT_EQ(vectors.size(), 80u);
    for (const tests::crypto::Vector& v: vectors) {
        const SecureBuffer okm = kdf::hkdf(tests::crypto::secret(v.at("IKM")), hex(v.at("Salt")), hex(v.at("Info")), std::stoul(v.at("L")));

        EXPECT_EQ(tests::crypto::bytes(okm), hex(v.at("OKM"))) << "Case " << v.at("Case");
    }
}

TEST(KdfTest, HkdfDefaultsAndRefusals) {
    const SecureBuffer ikm = passphrase("data key example");
    const std::vector<std::uint8_t> info = {'b', 'l', 'o', 'b', ':', '1'};

    EXPECT_EQ(kdf::hkdf(ikm, {}, info).size(), xnote::crypto::KEY_SIZE);
    EXPECT_FALSE(kdf::hkdf(ikm, {}, info).equals(kdf::hkdf(ikm, {}, {})));
    EXPECT_EQ(kdf::hkdf(ikm, {}, {}, 255 * 64).size(), 255u * 64);
    expectCode([&] {(void)kdf::hkdf(SecureBuffer(), {}, info);}, ExternalCode::CryptoInvalidKey);
    expectCode([&] {(void)kdf::hkdf(ikm, {}, info, 255 * 64 + 1);}, ExternalCode::CryptoInvalidSize);
    expectCode([&] {(void)kdf::hkdf(ikm, {}, info, 255 * 32 + 1, xnote::crypto::Digest::Sha256);}, ExternalCode::CryptoInvalidSize);
    expectCode([&] {(void)kdf::hkdf(ikm, {}, info, 0);}, ExternalCode::CryptoInvalidSize);
}
