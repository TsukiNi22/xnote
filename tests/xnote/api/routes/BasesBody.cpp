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
##  @file BasesBody.cpp

File Description:
##  Unit tests of the body of unlock and create: base64 of the passphrases, split in a body without secrets
\**************************************************************/

#include "xnote/api/routes/BasesBody.hpp"
#include "xnote/install/FakeOpener.hpp"
#include <gtest/gtest.h>
#include <string>

using tests::install::expectCode;
using tests::install::text;
using utils::exception::ExternalCode;
using xnote::api::BasesBody;

/* ------------------------------- decode ------------------------------- */

TEST(BasesBody, DecodesTheVectorsOfRfc4648) {
    EXPECT_EQ(text(BasesBody::decode("Zg==")), "f");
    EXPECT_EQ(text(BasesBody::decode("Zm8=")), "fo");
    EXPECT_EQ(text(BasesBody::decode("Zm9v")), "foo");
    EXPECT_EQ(text(BasesBody::decode("Zm9vYg==")), "foob");
    EXPECT_EQ(text(BasesBody::decode("Zm9vYmE=")), "fooba");
    EXPECT_EQ(text(BasesBody::decode("Zm9vYmFy")), "foobar");
}

TEST(BasesBody, PaddingIsOptional) {
    EXPECT_EQ(text(BasesBody::decode("Zg")), "f");
    EXPECT_EQ(text(BasesBody::decode("Zm8")), "fo");
    EXPECT_EQ(text(BasesBody::decode("Zm9vYg")), "foob");
}

TEST(BasesBody, DecodesEveryByteValue) {
    // 0x00 0xfb 0xff -> "APv/" (the characters + and / of the alphabet)
    const xnote::crypto::SecureBuffer buffer = BasesBody::decode("APv/");

    ASSERT_EQ(buffer.size(), 3U);
    EXPECT_EQ(buffer[0], 0x00);
    EXPECT_EQ(buffer[1], 0xfb);
    EXPECT_EQ(buffer[2], 0xff);
    EXPECT_EQ(BasesBody::decode("+/+/").size(), 3U);
}

TEST(BasesBody, RefusesWhatIsNotBase64) {
    for (const std::string bad: {std::string(""), std::string("="), std::string("===="), std::string("Z"), std::string("Zg="), std::string("Zg==="), std::string("Z g="), std::string("Zm9v\n"), std::string("Zm-v"), std::string("Zm_v"), std::string("Zm9\xc3\xa9"), std::string("Zg==Zg=="), std::string("Zm=v")})
        expectCode([bad] {(void)BasesBody::decode(bad);}, ExternalCode::InstallInvalidPassphrase);
}

TEST(BasesBody, TheSizeLimitIsOneKiB) {
    const std::string ok(1368, 'A'); // 1026 bytes: too long
    const std::string exact = std::string(1364, 'A') + "AA=="; // 1024 bytes

    EXPECT_EQ(BasesBody::decode(exact).size(), 1024U);
    expectCode([&] {(void)BasesBody::decode(std::string(1368, 'A'));}, ExternalCode::InstallInvalidPassphrase);
    expectCode([&] {(void)BasesBody::decode(std::string(100000, 'A'));}, ExternalCode::InstallInvalidPassphrase);
    (void)ok;
}

/* ------------------------------- split ------------------------------- */

TEST(BasesBody, SplitTakesThePassphraseOutOfTheBody) {
    const xnote::api::BasesBodyParts parts = BasesBody::split(R"({"passphrase":"Zm9vYmFy","readOnly":true})");

    EXPECT_TRUE(parts.hasPassphrase);
    EXPECT_FALSE(parts.hasDuress);
    EXPECT_EQ(text(parts.passphrase), "foobar");
    EXPECT_EQ(parts.redacted, R"({"passphrase":"","readOnly":true})");
    EXPECT_EQ(parts.redacted.find("Zm9v"), std::string::npos);
}

TEST(BasesBody, SplitTakesTheDuressPassphraseToo) {
    const xnote::api::BasesBodyParts parts = BasesBody::split(R"({"mode":"vault","passphrase":"Zm9v","duress":{"action":"decoy","passphrase":"YmFy"},"name":"x"})");

    EXPECT_TRUE(parts.hasPassphrase);
    EXPECT_TRUE(parts.hasDuress);
    EXPECT_EQ(text(parts.passphrase), "foo");
    EXPECT_EQ(text(parts.duress), "bar");
    EXPECT_EQ(parts.redacted, R"({"mode":"vault","passphrase":"","duress":{"action":"decoy","passphrase":""},"name":"x"})");
}

TEST(BasesBody, SplitWithoutSecretsKeepsTheBody) {
    const std::string body = R"({"readOnly": false, "list": [1, 2, {"passphrase": "kept"}], "text": "a \"quoted\" \\ value"})";
    const xnote::api::BasesBodyParts parts = BasesBody::split(body);

    EXPECT_FALSE(parts.hasPassphrase);
    EXPECT_FALSE(parts.hasDuress);
    EXPECT_EQ(parts.redacted, body);
}

TEST(BasesBody, OnlyTheTopLevelAndDuressMembersAreSecrets) {
    const xnote::api::BasesBodyParts parts = BasesBody::split(R"({"other":{"passphrase":"Zm9v"},"duress":{"x":{"passphrase":"Zm9v"}}})");

    EXPECT_FALSE(parts.hasPassphrase);
    EXPECT_FALSE(parts.hasDuress);
}

TEST(BasesBody, ASlashMayBeEscaped) {
    const xnote::api::BasesBodyParts parts = BasesBody::split(R"({"passphrase":"APv\/"})");

    ASSERT_TRUE(parts.hasPassphrase);
    EXPECT_EQ(parts.passphrase.size(), 3U);
    EXPECT_EQ(parts.passphrase[2], 0xff);
}

TEST(BasesBody, OtherEscapesInAPassphraseAreRefused) {
    expectCode([] {(void)BasesBody::split(R"({"passphrase":"Zm9\u0076"})");}, ExternalCode::InstallInvalidPassphrase);
    expectCode([] {(void)BasesBody::split(R"({"passphrase":"Zm9\n"})");}, ExternalCode::InstallInvalidPassphrase);
}

TEST(BasesBody, ADuplicatedPassphraseKeyIsRefused) {
    expectCode([] {(void)BasesBody::split(R"({"passphrase":"Zm9v","passphrase":"YmFy"})");}, ExternalCode::ApiBadRequest);
    expectCode([] {(void)BasesBody::split(R"({"duress":{"passphrase":"Zm9v","passphrase":"YmFy"}})");}, ExternalCode::ApiBadRequest);
}

TEST(BasesBody, ABadPassphraseIsRefused) {
    expectCode([] {(void)BasesBody::split(R"({"passphrase":"not base64!"})");}, ExternalCode::InstallInvalidPassphrase);
    expectCode([] {(void)BasesBody::split(R"({"passphrase":""})");}, ExternalCode::InstallInvalidPassphrase);
    expectCode([] {(void)BasesBody::split(R"({"duress":{"passphrase":"%%%%"}})");}, ExternalCode::InstallInvalidPassphrase);
}

TEST(BasesBody, ANonStringPassphraseIsLeftToTheJsonParser) {
    const xnote::api::BasesBodyParts parts = BasesBody::split(R"({"passphrase":12})");

    EXPECT_FALSE(parts.hasPassphrase);
    EXPECT_EQ(parts.redacted, R"({"passphrase":12})");
}

TEST(BasesBody, BrokenTextIsABadRequest) {
    expectCode([] {(void)BasesBody::split(R"({"passphrase":"Zm9v)");}, ExternalCode::ApiBadRequest);
    expectCode([] {(void)BasesBody::split("}}");}, ExternalCode::ApiBadRequest);
    expectCode([] {(void)BasesBody::split(std::string(20, '['));}, ExternalCode::ApiBadRequest);
}

TEST(BasesBody, EmptyBody) {
    const xnote::api::BasesBodyParts parts = BasesBody::split("");

    EXPECT_FALSE(parts.hasPassphrase);
    EXPECT_TRUE(parts.redacted.empty());
}
