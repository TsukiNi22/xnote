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
##  @file Generator.cpp

File Description:
##  Tests of the generator: options, hash vectors and SSH keys
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/vault/generator/Generator.hpp"
#include "xnote/vault/generator/Ssh.hpp"
#include "xnote/api/Support.hpp"
#include "tools/TempDir.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>
#include <cctype>
#include <set>

namespace {

namespace generator = xnote::vault::generator;
namespace ssh = xnote::vault::ssh;
using utils::exception::ExternalCode;

std::string text_of(const xnote::crypto::SecureBuffer& buffer)
{
    return std::string(reinterpret_cast<const char*>(buffer.data()), buffer.size());
}

std::span<const std::uint8_t> bytes_of(const std::string_view text)
{
    return std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size());
}

std::string hash_of(const std::string_view text, const std::vector<std::string>& steps)
{
    return generator::hash(bytes_of(text), steps, "hex");
}

} // namespace

TEST(VaultGenerator, password_follows_its_options)
{
    generator::PasswordOptions options;

    options.length = 24;
    options.avoidAmbiguous = true;
    options.noRepeat = true;
    options.min = {2, 2, 2, 2, 0};
    for (int round = 0; round < 50; ++round) {
        const std::string out = text_of(generator::password(options));

        EXPECT_EQ(out.size(), 24U);
        EXPECT_EQ(out.find_first_of("O0oIl1|"), std::string::npos);
        EXPECT_EQ(std::set<char>(out.begin(), out.end()).size(), out.size());
        EXPECT_GE(std::count_if(out.begin(), out.end(), [](const unsigned char c) {return std::isdigit(c) != 0;}), 2);
        EXPECT_GE(std::count_if(out.begin(), out.end(), [](const unsigned char c) {return std::isupper(c) != 0;}), 2);
    }
}

TEST(VaultGenerator, refuses_options_out_of_their_limits)
{
    generator::PasswordOptions options;

    options.length = 3;
    tests::api::expectCode([&options] {(void)generator::password(options);}, ExternalCode::VaultInvalidGenerator);
    tests::api::expectCode([] {(void)generator::token(0, "hex");}, ExternalCode::VaultInvalidGenerator);
    tests::api::expectCode([] {(void)generator::token(16, "base9");}, ExternalCode::VaultInvalidGenerator);
    tests::api::expectCode([] {(void)hash_of("abc", {"md5"});}, ExternalCode::VaultInvalidGenerator);
}

TEST(VaultGenerator, passphrase_and_token_shapes)
{
    generator::PassphraseOptions options;

    options.words = 6;
    options.separator = ".";

    const std::string phrase = text_of(generator::passphrase(options));

    EXPECT_EQ(std::count(phrase.begin(), phrase.end(), '.'), 5);
    EXPECT_EQ(generator::token(16, "hex").size(), 32U);
    EXPECT_NE(text_of(generator::token(16, "hex")), text_of(generator::token(16, "hex")));
    generator::mix(bytes_of("timings of a test"));
}

TEST(VaultGenerator, encodes_like_rfc_4648)
{
    EXPECT_EQ(generator::encode(bytes_of("foobar"), "hex"), "666f6f626172");
    EXPECT_EQ(generator::encode(bytes_of("foobar"), "base64"), "Zm9vYmFy");
    EXPECT_EQ(generator::encode(bytes_of("foob"), "base32").substr(0, 7), "MZXW6YQ");
}

TEST(VaultGenerator, hashes_give_the_known_digests)
{
    EXPECT_EQ(hash_of("abc", {"sha256"}), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(hash_of("abc", {"sha3-256"}), "3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532");
    EXPECT_EQ(hash_of("abc", {"blake2b"}), "ba80a53f981c4d0d6a2797b69f12f6e94c212f14685ac4b74b12bb6fdbffa2d17d87c5392aab792dc252d5de4533cc9518d38aa8dbf1925ab92386edd4009923");
    EXPECT_EQ(hash_of("", {"blake3"}), "af1349b9f5f9a1a6a0404dea36dcc9499bcb25c9adc112b7cc9a93cae41f3262");
    EXPECT_EQ(hash_of("abc", {"blake3"}), "6437b3ac38465133ffb63b75273a8db548c558465d79db03fd359c6cd5bd9d85");
    EXPECT_EQ(hash_of("abc", {"sha256", "sha256"}), "4f8b42c22dd3729b519ba6f68d2da7cc5b2d606d05daed5ad5128cc03e6c6358");
    EXPECT_EQ(hash_of("abc", {"argon2id"}).rfind("$argon2id$v=19$", 0), 0U);
}

// The reference implementation reads the key back: ssh-keygen gives the same public key from the private file
TEST(VaultSsh, keys_open_with_ssh_keygen)
{
    const std::string pass = "fake passphrase one";
    const xnote::crypto::SecureBuffer secret = xnote::crypto::SecureBuffer::from(bytes_of(pass));

    if (std::system("command -v ssh-keygen > /dev/null 2>&1") != 0) GTEST_SKIP() << "no ssh-keygen";
    for (const char* algorithm: {"ed25519", "ecdsa-p256", "rsa3072"}) {
        const tests::tools::TempDir temp;
        const std::string file = (temp.path() / "key").string();
        const std::string shown = (temp.path() / "public").string();
        const ssh::Key key = ssh::generate(algorithm, secret, "otter@example.org", 4);
        std::string line;

        std::ofstream(file, std::ios::binary) << text_of(key.privateText);
        std::filesystem::permissions(file, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
        ASSERT_EQ(std::system(("ssh-keygen -y -P '" + pass + "' -f '" + file + "' > '" + shown + "'").c_str()), 0) << algorithm;

        std::ifstream in(shown);

        std::getline(in, line);
        EXPECT_EQ(line.substr(0, key.publicLine.rfind(' ')), key.publicLine.substr(0, key.publicLine.rfind(' '))) << algorithm;
        EXPECT_EQ(key.fingerprint.rfind("SHA256:", 0), 0U);
    }
}

TEST(VaultSsh, needs_a_passphrase)
{
    const xnote::crypto::SecureBuffer secret = xnote::crypto::SecureBuffer::from(bytes_of("short"));

    tests::api::expectCode([&secret] {(void)ssh::generate("ed25519", secret, "x");}, ExternalCode::VaultInvalidGenerator);
}
