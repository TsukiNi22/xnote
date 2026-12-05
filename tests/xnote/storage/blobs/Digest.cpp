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
##  @file Digest.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/Digest.hpp"
#include "xnote/crypto/SecureBuffer.hpp"
#include <gtest/gtest.h>
#include <cstdint>
#include <string>
#include <span>

namespace {

std::span<const std::uint8_t> bytes(const std::string& text)
{
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

std::string hex(const std::string& raw)
{
    constexpr const char* digits = "0123456789abcdef";
    std::string out;

    for (const char c: raw) {
        out += digits[(static_cast<unsigned char>(c) >> 4) & 0x0F];
        out += digits[static_cast<unsigned char>(c) & 0x0F];
    }
    return out;
}

}

TEST(BlobDigest, Sha256Vectors) { // FIPS 180-4: "abc" and the empty message
    xnote::storage::blobs::Digest abc;
    xnote::storage::blobs::Digest empty;

    abc.update(bytes("abc"));
    EXPECT_EQ(hex(abc.finish()), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(hex(empty.finish()), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
}

TEST(BlobDigest, PiecesGiveTheSameDigest) {
    xnote::storage::blobs::Digest whole;
    xnote::storage::blobs::Digest parts;

    whole.update(bytes("abcdef"));
    parts.update(bytes("ab"));
    parts.update(bytes("cdef"));
    EXPECT_EQ(whole.finish(), parts.finish());
}

TEST(BlobDigest, HmacSha256Rfc4231Case2) {
    const std::string key = "Jefe";
    xnote::storage::blobs::Digest mac(xnote::crypto::SecureBuffer::from(bytes(key)));

    mac.update(bytes("what do ya want for nothing?"));
    EXPECT_EQ(hex(mac.finish()), "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
}

TEST(BlobDigest, TheKeyChangesTheHash) {
    const std::string one = "key one example";
    const std::string two = "key two example";
    xnote::storage::blobs::Digest a(xnote::crypto::SecureBuffer::from(bytes(one)));
    xnote::storage::blobs::Digest b(xnote::crypto::SecureBuffer::from(bytes(two)));
    xnote::storage::blobs::Digest plain;

    a.update(bytes("same"));
    b.update(bytes("same"));
    plain.update(bytes("same"));
    const std::string ha = a.finish();

    EXPECT_NE(ha, b.finish());
    EXPECT_NE(ha, plain.finish());
}

TEST(BlobDigest, FinishTwiceIsRefused) {
    xnote::storage::blobs::Digest digest;

    (void)digest.finish();
    EXPECT_THROW((void)digest.finish(), utils::exception::IException);
}
