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
##  @file SealedFile.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/SealedTest.hpp"
#include "xnote/storage/sealed/SealedFile.hpp"
#include "xnote/storage/sealed/SealedType.hpp"
#include "xnote/storage/sealed/Format.hpp"
#include "xnote/storage/TempBase.hpp"
#include "xnote/crypto/Envelope.hpp"
#include "xnote/crypto/Aead.hpp"
#include "xnote/crypto/Kdf.hpp"
#include <gtest/gtest.h>
#include <system_error>
#include <filesystem>
#include <functional>
#include <algorithm>
#include <optional>
#include <cstdint>
#include <cstddef>
#include <fstream>
#include <vector>
#include <array>
#include <span>

namespace sealed = xnote::storage::sealed;
namespace format = xnote::storage::sealed::format;
using tests::sealed::secret;

/* ------------------------------- helpers ------------------------------- */

namespace {

constexpr std::size_t CHUNK = xnote::crypto::CHUNK_SIZE;

std::filesystem::path file_of(const tests::storage::TempBase& temp) // xstyle: ignore CPP-SINGLE-STATEMENT (file-local helper)
{
    return temp.getFolder() / "base.xnote";
}

// A sealed file with image (and other for the duress slot), closed
void make(const tests::storage::TempBase& temp, const std::vector<std::uint8_t>& image, const sealed::DuressAction duress = sealed::DuressAction::None, const std::vector<std::uint8_t>& other = {}, const int max_failures = 5)
{
    sealed::SealedFile file(temp.getFolder());
    const xnote::crypto::SecureBuffer duress_pass = secret(tests::sealed::DURESS);

    file.create(tests::sealed::spec(duress, max_failures), secret(tests::sealed::REAL), &duress_pass, image, other);
}

// unlock with passphrase in a new object: the status and the image
sealed::UnlockResult unlock(const tests::storage::TempBase& temp, const char* passphrase, std::vector<std::uint8_t>* image = nullptr)
{
    sealed::SealedFile file(temp.getFolder());
    xnote::crypto::SecureBuffer out;
    const sealed::UnlockResult result = file.unlock(secret(passphrase), out);

    if (image) image->assign(out.begin(), out.end());
    return result;
}

// The bytes of region i of the file
std::vector<std::uint8_t> region_bytes(const tests::storage::TempBase& temp, const std::size_t i)
{
    const sealed::Header header = sealed::SealedFile::probe(temp.getFolder());
    const std::vector<std::uint8_t> bytes = tests::sealed::load(file_of(temp));
    const auto begin = bytes.begin() + static_cast<std::ptrdiff_t>(format::regionOffset(header, i));

    return std::vector<std::uint8_t>(begin, begin + static_cast<std::ptrdiff_t>(header.regionSizes[i]));
}

// The plain text of the slot passphrase opens (nullopt when none)
std::optional<xnote::crypto::SecureBuffer> open_slot(const sealed::Header& header, const char* passphrase)
{
    const xnote::crypto::SecureBuffer kek = xnote::crypto::kdf::argon2id(secret(passphrase), header.salt, header.params);

    for (std::size_t i = 0; i < sealed::SLOT_COUNT; ++i) {
        try {
            return xnote::crypto::aead::open(kek, header.slots[i], format::slotAad(header, i));
        } catch (const utils::exception::IException&) {}
    }
    return std::nullopt;
}

// The file can be written by this process (false: read-only, the permission tests run)
bool writable(const std::filesystem::path& file)
{
    std::ofstream stream(file, std::ios::binary | std::ios::app);

    return stream.is_open();
}

}

/* ------------------------------- round trip ------------------------------- */

TEST(SealedFile, RoundTripSizesAroundTheChunk) {
    for (const std::size_t size: {std::size_t{1}, CHUNK - 9, CHUNK - 8, CHUNK - 7, CHUNK, 2 * CHUNK + 1}) {
        tests::storage::TempBase temp(true);
        const std::vector<std::uint8_t> image = tests::sealed::pattern(size, static_cast<std::uint8_t>(size));
        std::vector<std::uint8_t> read;
        sealed::Header header;

        make(temp, image);
        EXPECT_EQ(unlock(temp, tests::sealed::REAL, &read).status, sealed::UnlockStatus::Opened) << size;
        EXPECT_EQ(read, image) << size;
        header = sealed::SealedFile::probe(temp.getFolder());
        EXPECT_EQ(std::filesystem::file_size(file_of(temp)), header.size + header.regionSizes[0] + header.regionSizes[1]);
        EXPECT_TRUE(header.regionSizes[0] == sealed::SAVE_SALT_SIZE + xnote::crypto::envelope::sealedSize(format::padme(8 + size)) || header.regionSizes[1] == sealed::SAVE_SALT_SIZE + xnote::crypto::envelope::sealedSize(format::padme(8 + size))) << size;
    }
}

TEST(SealedFile, NoDuressLooksLikeAnEmptyDecoy) {
    tests::storage::TempBase temp(true);
    sealed::Header header;

    make(temp, tests::sealed::pattern(1000, 1));
    header = sealed::SealedFile::probe(temp.getFolder());
    EXPECT_EQ(header.regionSizes[0], header.regionSizes[1]); // both padded to 1 MiB
    EXPECT_EQ(header.regionSizes[0], sealed::SAVE_SALT_SIZE + xnote::crypto::envelope::sealedSize(sealed::PADDING_MIN));
    EXPECT_EQ(header.counter.failures, 0u);
    EXPECT_EQ(header.alias, "work-example");
    EXPECT_EQ(header.level, 3);
    EXPECT_EQ(unlock(temp, tests::sealed::DURESS).status, sealed::UnlockStatus::WrongPassphrase);
}

TEST(SealedFile, SaveReplacesTheOpenRegionOnly) {
    tests::storage::TempBase temp(true);
    const std::vector<std::uint8_t> decoy = tests::sealed::pattern(5000, 2);
    const std::vector<std::uint8_t> changed = tests::sealed::pattern(CHUNK + 100, 3);
    std::array<std::vector<std::uint8_t>, 2> before;
    std::array<std::vector<std::uint8_t>, 2> after;
    std::vector<std::uint8_t> read;

    make(temp, tests::sealed::pattern(4000, 1), sealed::DuressAction::Decoy, decoy);
    before = {region_bytes(temp, 0), region_bytes(temp, 1)};
    {
        sealed::SealedFile file(temp.getFolder());
        xnote::crypto::SecureBuffer image;

        ASSERT_EQ(file.unlock(secret(tests::sealed::REAL), image).status, sealed::UnlockStatus::Opened);
        file.save(changed);
    }
    after = {region_bytes(temp, 0), region_bytes(temp, 1)};
    EXPECT_NE(before[0] == after[0], before[1] == after[1]); // exactly one region changed, the other copied byte for byte
    EXPECT_EQ(unlock(temp, tests::sealed::REAL, &read).status, sealed::UnlockStatus::Opened);
    EXPECT_EQ(read, changed);
    EXPECT_EQ(unlock(temp, tests::sealed::DURESS, &read).status, sealed::UnlockStatus::Opened);
    EXPECT_EQ(read, decoy);
}

/* ------------------------------- counter ------------------------------- */

TEST(SealedFile, WrongPassphraseCountsThenDestroys) {
    tests::storage::TempBase temp(true);
    sealed::UnlockResult result;

    make(temp, tests::sealed::pattern(100, 1), sealed::DuressAction::None, {}, 3);
    result = unlock(temp, tests::sealed::WRONG);
    EXPECT_EQ(result.status, sealed::UnlockStatus::WrongPassphrase);
    EXPECT_EQ(result.remaining, 2);
    EXPECT_EQ(sealed::SealedFile::probe(temp.getFolder()).counter.failures, 1u);
    EXPECT_EQ(unlock(temp, tests::sealed::WRONG).remaining, 1);
    tests::sealed::store(temp.getFolder() / "base.prev", tests::sealed::load(file_of(temp)));
    EXPECT_EQ(unlock(temp, tests::sealed::WRONG).status, sealed::UnlockStatus::Destroyed);
    EXPECT_FALSE(std::filesystem::exists(file_of(temp)));
    EXPECT_FALSE(std::filesystem::exists(temp.getFolder() / "base.prev"));
}

TEST(SealedFile, CounterSurvivesACrashAndResets) {
    tests::storage::TempBase temp(true);

    make(temp, tests::sealed::pattern(100, 1));
    (void)unlock(temp, tests::sealed::WRONG); // the object is gone: only the file remembers
    (void)unlock(temp, tests::sealed::WRONG);
    EXPECT_EQ(sealed::SealedFile::probe(temp.getFolder()).counter.failures, 2u);
    EXPECT_EQ(unlock(temp, tests::sealed::REAL).status, sealed::UnlockStatus::Opened);
    EXPECT_EQ(sealed::SealedFile::probe(temp.getFolder()).counter.failures, 0u);
    EXPECT_EQ(unlock(temp, tests::sealed::WRONG).remaining, 4);
}

TEST(SealedFile, DestroyCutShortEndsWithoutAKdf) {
    tests::storage::TempBase temp(true);
    std::vector<std::uint8_t> bytes;
    sealed::Header header;

    make(temp, tests::sealed::pattern(100, 1), sealed::DuressAction::None, {}, 2);
    header = sealed::SealedFile::probe(temp.getFolder());
    bytes = tests::sealed::load(file_of(temp));

    const sealed::Counter limit = {header.counter.seq + 1, 2};
    const std::array<std::uint8_t, sealed::COUNTER_RECORD_SIZE> record = format::counterRecord(limit, header.fileId);

    std::copy(record.begin(), record.end(), bytes.begin() + static_cast<std::ptrdiff_t>(format::counterOffset(limit)));
    tests::sealed::store(file_of(temp), bytes);
    EXPECT_EQ(unlock(temp, tests::sealed::REAL).status, sealed::UnlockStatus::Destroyed); // even the right passphrase
    EXPECT_FALSE(std::filesystem::exists(file_of(temp)));
}

TEST(SealedFile, MaxFailuresZeroNeverDestroys) {
    tests::storage::TempBase temp(true);

    make(temp, tests::sealed::pattern(100, 1), sealed::DuressAction::None, {}, 0);
    for (int i = 0; i < 3; ++i) {
        const sealed::UnlockResult result = unlock(temp, tests::sealed::WRONG);

        EXPECT_EQ(result.status, sealed::UnlockStatus::WrongPassphrase);
        EXPECT_FALSE(result.remaining.has_value());
    }
    EXPECT_EQ(sealed::SealedFile::probe(temp.getFolder()).counter.failures, 3u);
    EXPECT_EQ(unlock(temp, tests::sealed::REAL).status, sealed::UnlockStatus::Opened);
}

TEST(SealedFile, SaveWritesTwoValidRecords) {
    tests::storage::TempBase temp(true);
    std::vector<std::uint8_t> bytes;
    sealed::Header header;

    make(temp, tests::sealed::pattern(100, 1));
    (void)unlock(temp, tests::sealed::WRONG);
    {
        sealed::SealedFile file(temp.getFolder());
        xnote::crypto::SecureBuffer image;

        ASSERT_EQ(file.unlock(secret(tests::sealed::REAL), image).status, sealed::UnlockStatus::Opened);
        file.save(tests::sealed::pattern(200, 2));
    }
    header = sealed::SealedFile::probe(temp.getFolder());
    bytes = tests::sealed::load(file_of(temp));
    for (const std::size_t record: {sealed::COUNTER_OFFSET, sealed::COUNTER_OFFSET + sealed::COUNTER_RECORD_SIZE}) {
        std::vector<std::uint8_t> one = bytes;
        std::optional<sealed::Counter> counter;

        std::fill_n(one.begin() + static_cast<std::ptrdiff_t>(record), sealed::COUNTER_RECORD_SIZE, 0); // the other record alone
        counter = format::readCounter(std::span<const std::uint8_t>(one).first(header.size), header.fileId);
        ASSERT_TRUE(counter.has_value());
        EXPECT_EQ(counter->failures, 0u);
    }
}

TEST(SealedFile, BothRecordsDamagedStartAgain) {
    tests::storage::TempBase temp(true);
    std::vector<std::uint8_t> bytes;
    sealed::UnlockResult result;

    make(temp, tests::sealed::pattern(100, 1));
    bytes = tests::sealed::load(file_of(temp));
    std::fill_n(bytes.begin() + sealed::COUNTER_OFFSET, 2 * sealed::COUNTER_RECORD_SIZE, 0xee);
    tests::sealed::store(file_of(temp), bytes);
    EXPECT_FALSE(sealed::SealedFile::probe(temp.getFolder()).counterValid);
    result = unlock(temp, tests::sealed::REAL);
    EXPECT_EQ(result.status, sealed::UnlockStatus::Opened);
    EXPECT_TRUE(result.counterReset);
    EXPECT_TRUE(sealed::SealedFile::probe(temp.getFolder()).counterValid);
}

TEST(SealedFile, ReadOnlyFileOpensWithMaxFailuresZero) {
    tests::storage::TempBase temp(true);
    tests::storage::TempBase strict(true);
    std::vector<std::uint8_t> read;

    make(temp, tests::sealed::pattern(100, 1), sealed::DuressAction::None, {}, 0);
    make(strict, tests::sealed::pattern(100, 1), sealed::DuressAction::None, {}, 3);
    std::filesystem::permissions(file_of(temp), std::filesystem::perms::owner_read);
    std::filesystem::permissions(file_of(strict), std::filesystem::perms::owner_read);
    if (writable(file_of(temp))) {
        std::filesystem::permissions(file_of(temp), std::filesystem::perms::owner_all);
        std::filesystem::permissions(file_of(strict), std::filesystem::perms::owner_all);
        GTEST_SKIP() << "the permissions do not bind this user";
    }
    EXPECT_EQ(unlock(temp, tests::sealed::REAL, &read).status, sealed::UnlockStatus::Opened); // best effort counter
    EXPECT_EQ(read, tests::sealed::pattern(100, 1));
    tests::storage::expectCode([&](void) {(void)unlock(strict, tests::sealed::REAL);}, utils::exception::ExternalCode::StorageIo); // a counter that cannot be written refuses
    std::filesystem::permissions(file_of(temp), std::filesystem::perms::owner_all);
    std::filesystem::permissions(file_of(strict), std::filesystem::perms::owner_all);
}

/* ------------------------------- duress ------------------------------- */

TEST(SealedFile, DuressDecoyOpensItsOwnRegion) {
    tests::storage::TempBase temp(true);
    const std::vector<std::uint8_t> real = tests::sealed::pattern(3000, 1);
    const std::vector<std::uint8_t> decoy = tests::sealed::pattern(2000, 2);
    std::vector<std::uint8_t> read;

    make(temp, real, sealed::DuressAction::Decoy, decoy);
    EXPECT_EQ(unlock(temp, tests::sealed::DURESS, &read).status, sealed::UnlockStatus::Opened);
    EXPECT_EQ(read, decoy);
    EXPECT_EQ(unlock(temp, tests::sealed::REAL, &read).status, sealed::UnlockStatus::Opened);
    EXPECT_EQ(read, real);

    const std::optional<xnote::crypto::SecureBuffer> slot = open_slot(sealed::SealedFile::probe(temp.getFolder()), tests::sealed::DURESS);

    ASSERT_TRUE(slot.has_value());
    EXPECT_EQ(slot->data()[xnote::crypto::KEY_SIZE], 0); // a decoy slot looks like a real one
}

TEST(SealedFile, DuressWipeDestroysTheRealSlot) {
    tests::storage::TempBase temp(true);
    tests::storage::TempBase copy(true);
    const std::vector<std::uint8_t> empty = tests::sealed::pattern(1500, 2);
    std::vector<std::uint8_t> read;
    std::optional<xnote::crypto::SecureBuffer> slot;

    make(temp, tests::sealed::pattern(3000, 1), sealed::DuressAction::Wipe, empty);
    slot = open_slot(sealed::SealedFile::probe(temp.getFolder()), tests::sealed::DURESS);
    ASSERT_TRUE(slot.has_value());
    EXPECT_EQ(slot->data()[xnote::crypto::KEY_SIZE], sealed::SLOT_FLAG_WIPE);
    tests::sealed::store(temp.getFolder() / "base.prev", tests::sealed::load(file_of(temp)));
    {
        sealed::SealedFile file(temp.getFolder());
        xnote::crypto::SecureBuffer image;

        ASSERT_EQ(file.unlock(secret(tests::sealed::DURESS), image).status, sealed::UnlockStatus::Opened);
        EXPECT_TRUE(std::equal(image.begin(), image.end(), empty.begin(), empty.end()));
        EXPECT_EQ(sealed::SealedFile::probe(temp.getFolder()).counter.failures, 0u);
        file.save(tests::sealed::pattern(1700, 3)); // the real region becomes random bytes
    }

    // the surviving slot is an ordinary one now, the real passphrase fails, in base.prev too
    slot = open_slot(sealed::SealedFile::probe(temp.getFolder()), tests::sealed::DURESS);
    ASSERT_TRUE(slot.has_value());
    EXPECT_EQ(slot->data()[xnote::crypto::KEY_SIZE], 0);
    EXPECT_FALSE(open_slot(sealed::SealedFile::probe(temp.getFolder()), tests::sealed::REAL).has_value());
    EXPECT_EQ(unlock(temp, tests::sealed::REAL).status, sealed::UnlockStatus::WrongPassphrase);
    EXPECT_EQ(unlock(temp, tests::sealed::DURESS, &read).status, sealed::UnlockStatus::Opened);
    EXPECT_EQ(read, tests::sealed::pattern(1700, 3));
    tests::sealed::store(file_of(copy), tests::sealed::load(temp.getFolder() / "base.prev"));
    EXPECT_FALSE(open_slot(sealed::SealedFile::probe(copy.getFolder()), tests::sealed::REAL).has_value());
    slot = open_slot(sealed::SealedFile::probe(copy.getFolder()), tests::sealed::DURESS);
    ASSERT_TRUE(slot.has_value());
    EXPECT_EQ(slot->data()[xnote::crypto::KEY_SIZE], 0);
}

TEST(SealedFile, RenameLeavesNoTraceInTheDecoy) {
    tests::storage::TempBase temp(true);
    const std::vector<std::uint8_t> decoy = tests::sealed::pattern(2000, 2);
    std::array<std::vector<std::uint8_t>, 2> before;
    sealed::Header header;
    std::vector<std::uint8_t> read;

    make(temp, tests::sealed::pattern(3000, 1), sealed::DuressAction::Decoy, decoy);
    before = {region_bytes(temp, 0), region_bytes(temp, 1)};
    {
        sealed::SealedFile file(temp.getFolder());
        xnote::crypto::SecureBuffer image;

        ASSERT_EQ(file.unlock(secret(tests::sealed::REAL), image).status, sealed::UnlockStatus::Opened);
        file.setListing("renamed-example", "", 0);
        EXPECT_TRUE(file.hasPending());
        EXPECT_EQ(sealed::SealedFile::probe(temp.getFolder()).alias, "work-example"); // at the next save
        file.save(image.span());
        EXPECT_FALSE(file.hasPending());
    }
    header = sealed::SealedFile::probe(temp.getFolder());
    EXPECT_EQ(header.alias, "renamed-example");
    EXPECT_EQ(header.displayName, "");
    EXPECT_EQ(header.maxFailures, 0);
    EXPECT_TRUE(region_bytes(temp, 0) == before[0] || region_bytes(temp, 1) == before[1]); // the decoy region as it was
    EXPECT_EQ(unlock(temp, tests::sealed::DURESS, &read).status, sealed::UnlockStatus::Opened);
    EXPECT_EQ(read, decoy);
}

/* ------------------------------- damage ------------------------------- */

TEST(SealedFile, TamperedHeaderBurnsNoTry) {
    tests::storage::TempBase temp(true);
    std::vector<std::uint8_t> bytes;

    make(temp, tests::sealed::pattern(100, 1));
    bytes = tests::sealed::load(file_of(temp));
    bytes[93] ^= 0x01; // alias
    tests::sealed::store(file_of(temp), bytes);
    tests::storage::expectCode([&](void) {(void)unlock(temp, tests::sealed::REAL);}, utils::exception::ExternalCode::StorageBaseInvalid);
    bytes[93] ^= 0x01;
    tests::sealed::store(file_of(temp), bytes);
    EXPECT_EQ(sealed::SealedFile::probe(temp.getFolder()).counter.failures, 0u);
}

TEST(SealedFile, TamperedBodyIsInvalid) {
    tests::storage::TempBase temp(true);
    std::vector<std::uint8_t> bytes;
    sealed::Header header;

    make(temp, tests::sealed::pattern(100, 1));
    header = sealed::SealedFile::probe(temp.getFolder());
    bytes = tests::sealed::load(file_of(temp));
    for (std::size_t i = 0; i < sealed::SLOT_COUNT; ++i)
        bytes[format::regionOffset(header, i) + 100] ^= 0x01;
    tests::sealed::store(file_of(temp), bytes);
    tests::storage::expectCode([&](void) {(void)unlock(temp, tests::sealed::REAL);}, utils::exception::ExternalCode::StorageBaseInvalid);
}

TEST(SealedFile, TruncatedFileIsInvalid) {
    tests::storage::TempBase temp(true);

    make(temp, tests::sealed::pattern(100, 1));
    std::filesystem::resize_file(file_of(temp), std::filesystem::file_size(file_of(temp)) - 1);
    tests::storage::expectCode([&](void) {(void)unlock(temp, tests::sealed::REAL);}, utils::exception::ExternalCode::StorageBaseInvalid);
    std::filesystem::resize_file(file_of(temp), 30);
    tests::storage::expectCode([&](void) {(void)unlock(temp, tests::sealed::REAL);}, utils::exception::ExternalCode::StorageBaseInvalid);
}

TEST(SealedFile, InterruptedSaveLeavesTheOldFile) {
    tests::storage::TempBase temp(true);
    const std::filesystem::path tmp = temp.getFolder() / "base.xnote.tmp";
    std::vector<std::uint8_t> before;
    std::vector<std::uint8_t> read;

    make(temp, tests::sealed::pattern(100, 1));
    tests::sealed::store(tmp, tests::sealed::pattern(5000, 9)); // a torn save of an earlier crash
    EXPECT_EQ(unlock(temp, tests::sealed::REAL).status, sealed::UnlockStatus::Opened);
    before = tests::sealed::load(file_of(temp));
    {
        sealed::SealedFile file(temp.getFolder());
        xnote::crypto::SecureBuffer image;

        ASSERT_EQ(file.unlock(secret(tests::sealed::REAL), image).status, sealed::UnlockStatus::Opened);
        before = tests::sealed::load(file_of(temp));
        std::filesystem::remove(tmp);
        std::filesystem::create_directories(tmp / "busy"); // the tmp file cannot be created
        tests::storage::expectCode([&](void) {file.save(tests::sealed::pattern(300, 4));}, utils::exception::ExternalCode::StorageIo);
        EXPECT_EQ(tests::sealed::load(file_of(temp)), before);
        std::filesystem::remove_all(tmp);
        file.save(tests::sealed::pattern(300, 4)); // the next trigger works
        EXPECT_FALSE(std::filesystem::exists(tmp));
    }
    EXPECT_EQ(unlock(temp, tests::sealed::REAL, &read).status, sealed::UnlockStatus::Opened);
    EXPECT_EQ(read, tests::sealed::pattern(300, 4));
}

/* ------------------------------- create ------------------------------- */

TEST(SealedFile, CreateRefusesBadSpecs) {
    tests::storage::TempBase temp(true);
    const std::vector<std::uint8_t> image = tests::sealed::pattern(100, 1);
    const xnote::crypto::SecureBuffer real = secret(tests::sealed::REAL);
    const xnote::crypto::SecureBuffer same = secret(tests::sealed::REAL);
    const xnote::crypto::SecureBuffer empty;
    sealed::SealedFile file(temp.getFolder());
    sealed::CreateSpec spec = tests::sealed::spec();
    const std::function<void(const sealed::CreateSpec&, const xnote::crypto::SecureBuffer&, const xnote::crypto::SecureBuffer*)> refused = [&](const sealed::CreateSpec& bad, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress) {
        tests::storage::expectCode([&](void) {file.create(bad, passphrase, duress, image, image);}, utils::exception::ExternalCode::StorageInvalidSpec);
    };

    spec.level = 2;
    refused(spec, real, nullptr);
    spec = tests::sealed::spec();
    spec.alias.clear();
    refused(spec, real, nullptr);
    spec = tests::sealed::spec();
    spec.maxFailures = 51;
    refused(spec, real, nullptr);
    spec = tests::sealed::spec();
    spec.params = {4, 1, 1}; // under 8 KiB per lane
    refused(spec, real, nullptr);
    refused(tests::sealed::spec(), empty, nullptr);
    refused(tests::sealed::spec(sealed::DuressAction::Decoy), real, nullptr);
    refused(tests::sealed::spec(sealed::DuressAction::Wipe), real, &same);
    EXPECT_FALSE(std::filesystem::exists(file_of(temp)));
    file.create(tests::sealed::spec(), real, nullptr, image, {});
    EXPECT_TRUE(file.isOpen());
    tests::storage::expectCode([&](void) {file.create(tests::sealed::spec(), real, nullptr, image, {});}, utils::exception::ExternalCode::StorageBaseExists);
}
