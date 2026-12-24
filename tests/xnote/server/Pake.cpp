/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Pake.cpp

File Description:
##  Unit tests of CPace: the vectors of draft-irtf-cfrg-cpace (X25519, SHA-512), initiator / responder
\**************************************************************/

#include "xnote/server/e2e/Interfaces.hpp"
#include "xnote/server/e2e/Envelope.hpp"
#include "xnote/server/e2e/Pake.hpp"
#include <gtest/gtest.h>
#include <optional>
#include <cstdint>
#include <cstddef>
#include <string>

namespace e2e = xnote::server::e2e;

namespace {

std::string unhex(const std::string& text)
{
    std::string out;

    for (std::size_t i = 0; i + 1 < text.size(); i += 2)
        out += static_cast<char>(std::stoul(text.substr(i, 2), nullptr, 16));
    return out;
}

e2e::Point point_of(const std::string& hex)
{
    const std::string bytes = unhex(hex);
    e2e::Point point = {};

    for (std::size_t i = 0; i < point.size() && i < bytes.size(); ++i)
        point[i] = static_cast<std::uint8_t>(bytes[i]);
    return point;
}

const std::string SID = unhex("7e4b4791d6a8ef019b936c79fb7f2c57");
const std::string CI = unhex("6f630b425f726573706f6e6465720b415f696e69746961746f72");
const std::string YA_SCALAR = unhex("21b4f4bd9e64ed355c3eb676a28ebedaf6d8f17bdc365995b319097153044080");
const std::string YB_SCALAR = unhex("848b0779ff415f0af4ea14df9dd1d3c29ac41d836c7808896c4eba19c51ac40a");

} // namespace

TEST(Pake, GeneratorOfTheDraft) {
    EXPECT_EQ(e2e::pake_generator(e2e::as_bytes("Password"), CI, SID), point_of("64e8099e3ea682cfdc5cb665c057ebb514d06bf23ebc9f743b51b82242327074"));
}

TEST(Pake, SharesSecretAndKeyOfTheDraft) {
    const e2e::Point g = e2e::pake_generator(e2e::as_bytes("Password"), CI, SID);
    const e2e::Point ya = e2e::pake_share(e2e::as_bytes(YA_SCALAR), g);
    const e2e::Point yb = e2e::pake_share(e2e::as_bytes(YB_SCALAR), g);

    EXPECT_EQ(ya, point_of("1b02dad6dbd29a07b6d28c9e04cb2f184f0734350e32bb7e62ff9dbcfdb63d15"));
    EXPECT_EQ(yb, point_of("20cda5955f82c4931545bcbf40758ce1010d7db4db2a907013d79c7a8fcf957f"));

    const std::optional<xnote::crypto::SecureBuffer> k = e2e::pake_secret(e2e::as_bytes(YA_SCALAR), yb);
    const std::optional<xnote::crypto::SecureBuffer> other = e2e::pake_secret(e2e::as_bytes(YB_SCALAR), ya);

    ASSERT_TRUE(k.has_value());
    ASSERT_TRUE(other.has_value());
    EXPECT_EQ(e2e::as_text(k->span()), unhex("f97fdfcfff1c983ed6283856a401de3191ca919902b323c5f950c9703df7297a"));
    EXPECT_EQ(e2e::as_text(other->span()), e2e::as_text(k->span()));

    const xnote::crypto::SecureBuffer isk = e2e::pake_key(SID, k->span(), ya, "ADa", yb, "ADb");

    EXPECT_EQ(e2e::as_text(isk.span()), unhex("a051ee5ee2499d16da3f69f430218b8ea94a18a45b67f9e86495b382c33d14a5c38cecc0cc834f960e39e0d1bf7d76b9ef5d54eecc5e0f386c97ad12da8c3d5f"));
    EXPECT_EQ(e2e::pake_tag(isk.span(), SID, ya, "ADa").size(), e2e::HASH_SIZE);
    EXPECT_NE(e2e::pake_tag(isk.span(), SID, ya, "ADa"), e2e::pake_tag(isk.span(), SID, yb, "ADb"));
}

TEST(Pake, ALowOrderShareAborts) {
    EXPECT_FALSE(e2e::pake_secret(e2e::as_bytes(YA_SCALAR), e2e::Point{}).has_value());
}

TEST(Envelope, OpensOnlyWithItsKeyAndData) {
    const std::string key(e2e::KEY_SIZE, '\x07');
    const std::string other(e2e::KEY_SIZE, '\x08');
    const std::string wire = e2e::seal(e2e::as_bytes(key), "aad", "fake frame for example.org");
    const std::optional<xnote::crypto::SecureBuffer> plain = e2e::open(e2e::as_bytes(key), "aad", wire);
    std::string broken = wire;

    ASSERT_TRUE(plain.has_value());
    EXPECT_EQ(e2e::as_text(plain->span()), "fake frame for example.org");
    broken.back() ^= 1;
    EXPECT_FALSE(e2e::open(e2e::as_bytes(key), "aad", broken).has_value());
    EXPECT_FALSE(e2e::open(e2e::as_bytes(key), "other", wire).has_value());
    EXPECT_FALSE(e2e::open(e2e::as_bytes(other), "aad", wire).has_value());
    EXPECT_FALSE(e2e::open(e2e::as_bytes(key), "aad", "short").has_value());
}

// computed with noble-ciphers, the library of the page: both sides speak the same XChaCha20-Poly1305
TEST(Envelope, OpensAFrameOfThePageLibrary) {
    const std::string key(e2e::KEY_SIZE, '\x07');
    const std::string wire = std::string(e2e::NONCE_SIZE, '\x09') + unhex("d81389ef5ccc0b039977285a0701278e5292daea2c04b38ed4ea66cb53b93f5ac554a47b074b68c77b94");
    const std::optional<xnote::crypto::SecureBuffer> plain = e2e::open(e2e::as_bytes(key), "xnote req\n1", wire);

    ASSERT_TRUE(plain.has_value());
    EXPECT_EQ(e2e::as_text(plain->span()), "fake frame for example.org");
}

TEST(Envelope, ReplayWindow) {
    e2e::Replay replay;

    EXPECT_FALSE(replay.accept(0));
    EXPECT_TRUE(replay.accept(2));
    EXPECT_TRUE(replay.accept(1));
    EXPECT_FALSE(replay.accept(1));
    EXPECT_FALSE(replay.accept(2));
    EXPECT_TRUE(replay.accept(100));
    EXPECT_TRUE(replay.accept(37));
    EXPECT_FALSE(replay.accept(36)); // 64 behind
    EXPECT_FALSE(replay.accept(37));
}

TEST(Envelope, Base64) {
    EXPECT_EQ(e2e::to_base64("xnote"), "eG5vdGU=");
    EXPECT_EQ(e2e::from_base64("eG5vdGU="), "xnote");
    EXPECT_FALSE(e2e::from_base64("eG5").has_value());
    EXPECT_FALSE(e2e::from_base64("!!!!").has_value());
}

TEST(Interfaces, Ranges) {
    EXPECT_TRUE(e2e::in_reach(e2e::Reach::Lan, 0x0A000001U));
    EXPECT_TRUE(e2e::in_reach(e2e::Reach::Lan, 0xAC1F0001U));
    EXPECT_TRUE(e2e::in_reach(e2e::Reach::Lan, 0xC0A80107U));
    EXPECT_FALSE(e2e::in_reach(e2e::Reach::Lan, 0xAC200001U));
    EXPECT_FALSE(e2e::in_reach(e2e::Reach::Lan, 0xC0000201U));
    EXPECT_TRUE(e2e::in_reach(e2e::Reach::Tailscale, 0x64400001U));
    EXPECT_TRUE(e2e::in_reach(e2e::Reach::Tailscale, 0x647FFFFFU));
    EXPECT_FALSE(e2e::in_reach(e2e::Reach::Tailscale, 0x64800000U));
    EXPECT_FALSE(e2e::in_reach(e2e::Reach::Lan, 0x64400001U));
}
