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
##  @file Aead.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/CryptoFixture.hpp"
#include "xnote/crypto/Random.hpp"
#include "xnote/crypto/Aead.hpp"
#include <gtest/gtest.h>
#include <functional>
#include <algorithm>
#include <cstdint>
#include <vector>
#include <array>
#include <span>

using utils::exception::ExternalCode;
using xnote::crypto::SecureBuffer;
using tests::crypto::expectCode;
using tests::crypto::hex;
namespace aead = xnote::crypto::aead;

/* ------------------------------- helpers ------------------------------- */

namespace {

const std::vector<std::uint8_t> PLAIN = {'n', 'o', 't', 'e', 's', ' ', 'e', 'x', 'a', 'm', 'p', 'l', 'e'};
const std::vector<std::uint8_t> AAD = {'b', 'a', 's', 'e', ':', '1'};

}

/* ---------------------------- NIST vectors ----------------------------- */

TEST(AeadTest, NistEncryptVectors) {
    const std::vector<tests::crypto::Vector> vectors = tests::crypto::load("aes256gcm_encrypt.rsp");

    ASSERT_EQ(vectors.size(), 375u);
    for (const tests::crypto::Vector& v: vectors) {
        const SecureBuffer key = tests::crypto::secret(v.at("Key"));
        const std::vector<std::uint8_t> nonce = hex(v.at("IV"));
        const std::vector<std::uint8_t> plain = hex(v.at("PT"));
        std::vector<std::uint8_t> sealed(plain.size() + xnote::crypto::TAG_SIZE);
        std::vector<std::uint8_t> expected = hex(v.at("CT"));
        const std::vector<std::uint8_t> tag = hex(v.at("Tag"));

        ASSERT_EQ(nonce.size(), xnote::crypto::NONCE_SIZE);
        aead::encrypt(key, std::span<const std::uint8_t, xnote::crypto::NONCE_SIZE>(nonce.data(), xnote::crypto::NONCE_SIZE), hex(v.at("AAD")), plain, sealed);
        expected.insert(expected.end(), tag.begin(), tag.end());
        EXPECT_EQ(sealed, expected) << "Count " << v.at("Count");
    }
}

TEST(AeadTest, NistDecryptVectors) {
    const std::vector<tests::crypto::Vector> vectors = tests::crypto::load("aes256gcm_decrypt.rsp");
    std::size_t refused = 0;

    ASSERT_EQ(vectors.size(), 375u);
    for (const tests::crypto::Vector& v: vectors) {
        const SecureBuffer key = tests::crypto::secret(v.at("Key"));
        const std::vector<std::uint8_t> nonce = hex(v.at("IV"));
        const std::vector<std::uint8_t> cipher = hex(v.at("CT"));
        const std::vector<std::uint8_t> tag = hex(v.at("Tag"));
        SecureBuffer plain(cipher.size());
        std::vector<std::uint8_t> sealed = cipher;

        sealed.insert(sealed.end(), tag.begin(), tag.end());
        const std::function<void(void)> run = [&] {aead::decrypt(key, std::span<const std::uint8_t, xnote::crypto::NONCE_SIZE>(nonce.data(), xnote::crypto::NONCE_SIZE), hex(v.at("AAD")), sealed, plain.span());};

        if (v.contains("FAIL")) {
            expectCode(run, ExternalCode::CryptoAuthFailed);
            EXPECT_TRUE(std::all_of(plain.begin(), plain.end(), [](const std::uint8_t byte) {return byte == 0;})) << "Count " << v.at("Count");
            refused++;
        } else {
            run();
            EXPECT_EQ(tests::crypto::bytes(plain), hex(v.at("PT"))) << "Count " << v.at("Count");
        }
    }
    EXPECT_EQ(refused, 191u);
}

/* -------------------------------- sealed ------------------------------- */

TEST(AeadTest, SealOpen) {
    const SecureBuffer key = xnote::crypto::random::secret(xnote::crypto::KEY_SIZE);
    const std::vector<std::uint8_t> sealed = aead::seal(key, PLAIN, AAD);

    ASSERT_EQ(sealed.size(), xnote::crypto::NONCE_SIZE + PLAIN.size() + xnote::crypto::TAG_SIZE);
    EXPECT_EQ(tests::crypto::bytes(aead::open(key, sealed, AAD)), PLAIN);
    EXPECT_NE(aead::seal(key, PLAIN, AAD), sealed); // a new nonce each time
}

TEST(AeadTest, SealOpenEmpty) {
    const SecureBuffer key = xnote::crypto::random::secret(xnote::crypto::KEY_SIZE);
    const std::vector<std::uint8_t> sealed = aead::seal(key, {});

    EXPECT_EQ(sealed.size(), xnote::crypto::NONCE_SIZE + xnote::crypto::TAG_SIZE);
    EXPECT_TRUE(aead::open(key, sealed).empty());
}

TEST(AeadTest, EveryTamperedByteIsRefused) {
    const SecureBuffer key = xnote::crypto::random::secret(xnote::crypto::KEY_SIZE);
    const std::vector<std::uint8_t> sealed = aead::seal(key, PLAIN, AAD);

    for (std::size_t i = 0; i < sealed.size(); i++) {
        std::vector<std::uint8_t> bad = sealed;

        bad[i] ^= 0x01;
        expectCode([&] {(void)aead::open(key, bad, AAD);}, ExternalCode::CryptoAuthFailed);
    }
}

TEST(AeadTest, WrongKeyOrAad) {
    const SecureBuffer key = xnote::crypto::random::secret(xnote::crypto::KEY_SIZE);
    const SecureBuffer other = xnote::crypto::random::secret(xnote::crypto::KEY_SIZE);
    const std::vector<std::uint8_t> sealed = aead::seal(key, PLAIN, AAD);

    expectCode([&] {(void)aead::open(other, sealed, AAD);}, ExternalCode::CryptoAuthFailed);
    expectCode([&] {(void)aead::open(key, sealed, {});}, ExternalCode::CryptoAuthFailed);
}

TEST(AeadTest, Truncated) {
    const SecureBuffer key = xnote::crypto::random::secret(xnote::crypto::KEY_SIZE);
    const std::vector<std::uint8_t> sealed = aead::seal(key, PLAIN);

    expectCode([&] {(void)aead::open(key, std::span(sealed).first(27));}, ExternalCode::CryptoTruncated);
    expectCode([&] {(void)aead::open(key, std::span(sealed).first(sealed.size() - 1));}, ExternalCode::CryptoAuthFailed);
}

TEST(AeadTest, InvalidKeyAndSizes) {
    const SecureBuffer short_key = xnote::crypto::random::secret(16);
    const SecureBuffer key = xnote::crypto::random::secret(xnote::crypto::KEY_SIZE);
    const std::array<std::uint8_t, xnote::crypto::NONCE_SIZE> nonce{};
    std::vector<std::uint8_t> sealed(PLAIN.size() + 1);

    expectCode([&] {(void)aead::seal(short_key, PLAIN);}, ExternalCode::CryptoInvalidKey);
    expectCode([&] {(void)aead::open(SecureBuffer(), std::vector<std::uint8_t>(40));}, ExternalCode::CryptoInvalidKey);
    expectCode([&] {aead::encrypt(key, nonce, {}, PLAIN, sealed);}, ExternalCode::CryptoInvalidSize);
}

TEST(AeadTest, InPlace) {
    const SecureBuffer key = xnote::crypto::random::secret(xnote::crypto::KEY_SIZE);
    const std::array<std::uint8_t, xnote::crypto::NONCE_SIZE> nonce{1, 2, 3};
    SecureBuffer buffer(PLAIN.size() + xnote::crypto::TAG_SIZE);

    std::copy(PLAIN.begin(), PLAIN.end(), buffer.span().begin());
    aead::encrypt(key, nonce, AAD, buffer.span().first(PLAIN.size()), buffer.span());
    EXPECT_FALSE(std::equal(PLAIN.begin(), PLAIN.end(), buffer.span().begin()));
    aead::decrypt(key, nonce, AAD, buffer.span(), buffer.span().first(PLAIN.size()));
    EXPECT_TRUE(std::equal(PLAIN.begin(), PLAIN.end(), buffer.span().begin()));
}
