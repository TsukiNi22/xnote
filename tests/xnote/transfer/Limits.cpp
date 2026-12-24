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
##  @file Limits.cpp

File Description:
##  Limits
\**************************************************************/

#include "xnote/transfer/vault/Kdbx.hpp"
#include "xnote/transfer/Fixtures.hpp"
#include <openssl/sha.h>           // SHA256
#include <gtest/gtest.h>
#include <algorithm>               // std::search
#include <cstdint>                 // std::uint8_t
#include <vector>                  // std::vector
#include <array>                   // std::array

namespace container = xnote::transfer::container;
using utils::exception::ExternalCode;
using Raw = std::vector<std::uint8_t>;

/* ------------------------------- Crafted 7z ------------------------------- */

namespace {

std::uint32_t crc32_of(const std::uint8_t* data, const std::size_t size)
{
    std::uint32_t crc = 0xFFFFFFFF;

    for (std::size_t i = 0; i < size; i++) {
        crc ^= data[i];
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320 & (0U - (crc & 1)));
    }
    return ~crc;
}

void little(Raw& out, const std::uint64_t value, const int width)
{
    for (int i = 0; i < width; i++)
        out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
}

// A 7z of its packed bytes and its header
xnote::transfer::File sevenzip(const Raw& packed, const Raw& header)
{
    Raw start;
    Raw out = {'7', 'z', 0xBC, 0xAF, 0x27, 0x1C, 0, 4};

    little(start, packed.size(), 8);
    little(start, header.size(), 8);
    little(start, crc32_of(header.data(), header.size()), 4);
    little(out, crc32_of(start.data(), start.size()), 4);
    out.insert(out.end(), start.begin(), start.end());
    out.insert(out.end(), packed.begin(), packed.end());
    out.insert(out.end(), header.begin(), header.end());

    xnote::transfer::File file = {"fake.7z", {}};

    file.bytes.append(out);
    return file;
}

} // namespace

TEST(Limits, SevenZipAnnouncingTooManyFiles) {
    // two stored folders of 60000 files each
    const Raw header = {0x01, 0x04, 0x06, 0x00, 0x01, 0x09, 0x00, 0x00, 0x07, 0x0B, 0x02, 0x00, 0x01, 0x01, 0x00, 0x01, 0x01, 0x00,
        0x0C, 0x00, 0x00, 0x00, 0x08, 0x0D, 0xC0, 0x60, 0xEA, 0xC0, 0x60, 0xEA, 0x00, 0x00, 0x00, 0x00};

    tests::api::expectCode([&] {static_cast<void>(container::unpack(sevenzip({}, header), nullptr));}, ExternalCode::TransferInvalidFile);
}

TEST(Limits, SevenZipWithAHugeCompressedHeader) {
    // an encoded header of 100 MiB from one packed byte
    const Raw header = {0x17, 0x06, 0x00, 0x01, 0x09, 0x01, 0x00, 0x07, 0x0B, 0x01, 0x00, 0x01, 0x01, 0x00, 0x0C, 0xE6, 0x00, 0x00, 0x40, 0x00, 0x00};

    tests::api::expectCode([&] {static_cast<void>(container::unpack(sevenzip({0x00}, header), nullptr));}, ExternalCode::TransferInvalidFile);
}

TEST(Limits, SevenZipAskingForTooManyKeys) {
    constexpr std::uint8_t FOLDERS = 17;
    const xnote::crypto::SecureBuffer password = tests::transfer::secret("fake passphrase for tests");
    Raw header = {0x01, 0x04, 0x06, 0x00, FOLDERS, 0x09};

    header.insert(header.end(), FOLDERS, 16);
    header.insert(header.end(), {0x00, 0x07, 0x0B, FOLDERS, 0x00});
    for (std::uint8_t i = 0; i < FOLDERS; i++) // AES only, a salt of its own for each folder, one round
        header.insert(header.end(), {0x01, 0x24, 0x06, 0xF1, 0x07, 0x01, 0x03, 0x80, 0x00, i});
    header.push_back(0x0C);
    header.insert(header.end(), FOLDERS, 16);
    header.insert(header.end(), {0x00, 0x00, 0x05, 0x00, 0x00, 0x00});

    const Raw packed(FOLDERS * 16, 0);

    tests::api::expectCode([&] {static_cast<void>(container::unpack(sevenzip(packed, header), &password));}, ExternalCode::TransferUnsupported);
}

/* ------------------------------- Crafted KDBX ------------------------------- */

TEST(Limits, KdbxAskingForHoursOfArgon2) {
    const xnote::crypto::SecureBuffer password = tests::transfer::secret("fake passphrase for tests");
    const xnote::crypto::SecureBuffer written = xnote::transfer::vault::kdbx::write({}, password);
    Raw file(written.data(), written.data() + written.size());
    std::size_t end = 12;
    std::array<std::uint8_t, 32> hash = {};
    std::vector<std::string> warnings;

    // the fields of the clear header, up to and with the end one: its SHA-256 follows
    while (end + 5 <= file.size()) {
        const std::uint8_t id = file[end];
        const std::size_t size = file[end + 1] | (file[end + 2] << 8) | (static_cast<std::size_t>(file[end + 3]) << 16);

        end += 5 + size;
        if (id == 0) break;
    }
    ASSERT_LE(end + hash.size(), file.size());
    for (const auto &[name, value]: {std::pair<std::uint8_t, std::uint64_t>{'M', 4ULL << 30}, {'I', 1000}}) {
        const Raw entry = {0x05, 1, 0, 0, 0, name, 8, 0, 0, 0}; // an UInt64 of the dictionary
        const auto found = std::search(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(end), entry.begin(), entry.end());

        ASSERT_NE(found, file.begin() + static_cast<std::ptrdiff_t>(end)) << name;
        for (int i = 0; i < 8; i++)
            found[static_cast<std::ptrdiff_t>(entry.size()) + i] = static_cast<std::uint8_t>(value >> (8 * i));
    }
    SHA256(file.data(), end, hash.data());
    std::copy(hash.begin(), hash.end(), file.begin() + static_cast<std::ptrdiff_t>(end));
    tests::api::expectCode([&] {static_cast<void>(xnote::transfer::vault::kdbx::read(file, &password, warnings));}, ExternalCode::TransferInvalidFile);
}
