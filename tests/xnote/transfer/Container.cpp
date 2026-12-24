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
##  @file Container.cpp

File Description:
##  Tests of the containers: round trips, passwords, entry names
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/transfer/container/Container.hpp"
#include "xnote/transfer/container/Sealed.hpp"
#include "xnote/transfer/Fixtures.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <vector>
#include <string>

namespace container = xnote::transfer::container;
using utils::exception::ExternalCode;

namespace {

std::vector<xnote::transfer::File> files(void)
{
    std::vector<xnote::transfer::File> out;

    out.push_back(xnote::transfer::makeFile("notes/one.md", "first fake note"));
    out.push_back(xnote::transfer::makeFile("two.txt", std::string(100000, 'k')));
    return out;
}

void expectSame(const std::vector<xnote::transfer::File>& found)
{
    for (const xnote::transfer::File& wanted: files()) {
        const auto it = std::find_if(found.begin(), found.end(), [&](const xnote::transfer::File& file) {return file.name == wanted.name;});

        ASSERT_NE(it, found.end()) << wanted.name;
        EXPECT_EQ(xnote::transfer::textOf(it->bytes), xnote::transfer::textOf(wanted.bytes));
    }
}

} // namespace

TEST(Container, RoundTripOfEveryType) {
    const xnote::crypto::SecureBuffer password = tests::transfer::secret("fake passphrase for tests");

    for (const char* name: {"zip", "7z", "tar.gz", "tar.zst"}) {
        SCOPED_TRACE(name);
        for (const xnote::crypto::SecureBuffer* key: {static_cast<const xnote::crypto::SecureBuffer*>(nullptr), &password}) {
            xnote::transfer::File packed = container::pack(files(), {container::typeOf(name), 1, key, "fake-export"});

            EXPECT_EQ(packed.name.rfind("fake-export.", 0), 0u);
            expectSame(container::unpack(std::move(packed), key));
        }
    }
}

TEST(Container, AnEncryptedArchiveNeedsItsPassword) {
    const xnote::crypto::SecureBuffer password = tests::transfer::secret("fake passphrase for tests");
    const xnote::crypto::SecureBuffer wrong = tests::transfer::secret("another fake one");

    for (const char* name: {"zip", "7z", "tar.gz"}) {
        SCOPED_TRACE(name);
        tests::api::expectCode([&] {static_cast<void>(container::unpack(container::pack(files(), {container::typeOf(name), 1, &password}), nullptr));}, ExternalCode::TransferPasswordRequired);
        tests::api::expectCode([&] {static_cast<void>(container::unpack(container::pack(files(), {container::typeOf(name), 1, &password}), &wrong));}, ExternalCode::TransferWrongPassword);
    }
}

TEST(Container, UnknownType) {
    tests::api::expectCode([] {static_cast<void>(container::typeOf("rar"));}, ExternalCode::TransferUnsupported);
}

TEST(Container, SafeNames) {
    EXPECT_TRUE(container::safeName("notes/one.md"));
    for (const char* name: {"", "/etc/passwd", "../up", "notes/../../up", "C:\\evil", "a\\..\\b"})
        EXPECT_FALSE(container::safeName(name)) << name;
}

TEST(Sealed, OnlyTheRightPasswordOpens) {
    const xnote::crypto::SecureBuffer password = tests::transfer::secret("fake passphrase for tests");
    const xnote::crypto::SecureBuffer wrong = tests::transfer::secret("another fake one");
    std::vector<std::uint8_t> sealed = container::seal(xnote::transfer::bytesOf("made-up content"), password);

    EXPECT_TRUE(container::isSealed(sealed));
    EXPECT_EQ(xnote::transfer::textOf(container::unseal(sealed, password)), "made-up content");
    tests::api::expectCode([&] {static_cast<void>(container::unseal(sealed, wrong));}, ExternalCode::TransferWrongPassword);
    sealed.back() ^= 1;
    EXPECT_ANY_THROW(static_cast<void>(container::unseal(sealed, password)));
}
