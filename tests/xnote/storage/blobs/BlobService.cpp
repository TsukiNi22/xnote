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
##  @file BlobService.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobTable.hpp"
#include "xnote/storage/blobs/BlobShred.hpp"
#include "xnote/storage/blobs/BlobTest.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/crypto/Envelope.hpp"
#include "xnote/storage/Sql.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <chrono>
#include <string>
#include <vector>
#include <thread>

namespace blobs = xnote::storage::blobs;
using Code = utils::exception::ExternalCode;
using tests::blobs::Rig;
using tests::storage::expectCode;

constexpr std::uint64_t MIB = 1024 * 1024;

/* ------------------------------- helpers ------------------------------- */

namespace {

// level 0: Open, 1: sealed (no padding), 3: sealed and restricted (Padme)
class BlobLevels: public ::testing::TestWithParam<int> {};

std::size_t files_in(const std::filesystem::path& folder)
{
    std::error_code error;
    std::size_t count = 0;

    for (const std::filesystem::directory_entry& entry: std::filesystem::directory_iterator(folder / "blobs", error))
        if (entry.is_regular_file()) ++count;
    return count;
}

void age(const std::filesystem::path& file, const int days)
{
    std::error_code error;

    std::filesystem::last_write_time(file, std::filesystem::file_time_type::clock::now() - std::chrono::hours(24 * days), error);
}

void media_record(Rig& rig, const std::string& id, const std::string& blob)
{
    (void)rig.worker->submit([id, blob](xnote::storage::Repository& repository) {
        return repository.create("media", "{\"blob\":\"" + blob + "\",\"type\":\"image\",\"title\":\"x\"}", {"Ada example", false}, id);
    }).get();
}

}

/* ------------------------------- round trips ------------------------------- */

TEST_P(BlobLevels, RoundTripOfSizesAroundTheRecords) {
    Rig rig(GetParam());

    rig.start();
    for (const std::size_t size: {std::size_t(8), std::size_t(9), std::size_t(1000), std::size_t(4095), std::size_t(4096), std::size_t(4097), std::size_t(MIB - 1), std::size_t(MIB), std::size_t(MIB + 1), std::size_t(2 * MIB), std::size_t(3 * MIB + 5)}) {
        const std::vector<std::uint8_t> bytes = tests::blobs::png(size, static_cast<std::uint8_t>(size % 251));
        const blobs::UploadResult result = rig.upload(bytes);

        ASSERT_FALSE(result.reused) << size;
        EXPECT_EQ(result.blob.size, size);
        EXPECT_EQ(result.blob.mime, "image/png");
        EXPECT_EQ(rig.read(rig.service->info(result.blob.id), 0, size - 1), bytes) << "size " << size;
        EXPECT_EQ(std::filesystem::file_size(rig.file(result.blob.id)), blobs::BlobFile::fileSize(size, GetParam() > 0, (GetParam() & 2) != 0)) << size;
    }
}

TEST_P(BlobLevels, RangesAtTheEdgesOfTheRecords) {
    Rig rig(GetParam());
    const std::size_t size = 3 * MIB + 17;
    const std::vector<std::uint8_t> bytes = tests::blobs::png(size);

    rig.start();
    const blobs::Blob blob = rig.upload(bytes).blob;

    for (const std::pair<std::uint64_t, std::uint64_t> range: std::vector<std::pair<std::uint64_t, std::uint64_t>>{{0, 0}, {0, 7}, {MIB - 1, MIB - 1}, {MIB - 1, MIB}, {MIB, MIB}, {MIB, 2 * MIB - 1}, {2 * MIB - 1, 2 * MIB}, {3 * MIB, size - 1}, {size - 1, size - 1}, {5, size - 6}, {0, size - 1}}) {
        const std::vector<std::uint8_t> got = rig.read(blob, range.first, range.second);

        ASSERT_EQ(got.size(), range.second - range.first + 1) << range.first << "-" << range.second;
        EXPECT_TRUE(std::equal(got.begin(), got.end(), bytes.begin() + static_cast<std::ptrdiff_t>(range.first))) << range.first << "-" << range.second;
    }
}

TEST_P(BlobLevels, ARangeOutsideTheBlobIsRefused) {
    Rig rig(GetParam());
    const std::vector<std::uint8_t> bytes = tests::blobs::png(100);

    rig.start();
    const blobs::Blob blob = rig.upload(bytes).blob;

    expectCode([&] {(void)rig.read(blob, 100, 100);}, Code::StorageBlobRange);
    expectCode([&] {(void)rig.read(blob, 5, 4);}, Code::StorageBlobRange);
    expectCode([&] {(void)rig.read(blob, 0, 1000);}, Code::StorageBlobRange);
}

TEST_P(BlobLevels, TheSameContentIsStoredOnce) {
    Rig rig(GetParam());
    const std::vector<std::uint8_t> bytes = tests::blobs::png(5000);
    const std::vector<std::uint8_t> other = tests::blobs::png(5000, 77);

    rig.start();
    const blobs::UploadResult first = rig.upload(bytes);
    const blobs::UploadResult second = rig.upload(bytes);
    const blobs::UploadResult different = rig.upload(other);

    EXPECT_FALSE(first.reused);
    EXPECT_TRUE(second.reused);
    EXPECT_EQ(first.blob.id, second.blob.id);
    EXPECT_NE(first.blob.id, different.blob.id);
    EXPECT_EQ(files_in(rig.temp.getFolder()), 2u); // no .part, no copy
    EXPECT_EQ(rig.service->usage().count, 2u);
    EXPECT_EQ(rig.service->usage().bytes, 10000u);
}

TEST_P(BlobLevels, RefusedTypesWriteNothing) {
    Rig rig(GetParam());
    const std::vector<std::uint8_t> html = {'<', 'h', 't', 'm', 'l', '>', '<', 's', 'c', 'r', 'i', 'p', 't', '>'};

    rig.start();
    expectCode([&] {(void)rig.upload(html, "image/png");}, Code::StorageBlobMime);
    expectCode([&] {(void)rig.upload(html, "text/html");}, Code::StorageBlobMime);
    expectCode([&] {(void)rig.upload(tests::blobs::png(100), "video/mp4");}, Code::StorageBlobMime);
    expectCode([&] {(void)rig.upload({}, "image/png");}, Code::StorageBlobMime);
    EXPECT_EQ(files_in(rig.temp.getFolder()), 0u);
    EXPECT_EQ(rig.service->usage().count, 0u);
}

TEST_P(BlobLevels, TheDeclaredLengthIsEnforced) {
    Rig rig(GetParam());
    const std::vector<std::uint8_t> bytes = tests::blobs::png(3000);

    rig.start();
    expectCode([&] {(void)rig.service->upload("image/png", blobs::MAX_BLOB + 1, tests::blobs::pump(bytes));}, Code::StorageBlobTooLarge);
    expectCode([&] {(void)rig.service->upload("image/png", 2000, tests::blobs::pump(bytes));}, Code::StorageBlobTooLarge); // more than announced
    expectCode([&] {(void)rig.service->upload("image/png", 4000, tests::blobs::pump(bytes));}, Code::StorageBlobDamaged); // less than announced
    EXPECT_EQ(files_in(rig.temp.getFolder()), 0u);
    EXPECT_FALSE(std::filesystem::exists(rig.temp.getFolder() / "blobs" / "x"));
    for (const std::filesystem::directory_entry& entry: std::filesystem::directory_iterator(rig.temp.getFolder() / "blobs")) ADD_FAILURE() << "left: " << entry.path();
}

TEST_P(BlobLevels, AThirdUploadAtOnceIsBusy) {
    Rig rig(GetParam());

    rig.start();
    const std::shared_ptr<blobs::BlobUpload> one = rig.store->begin("image/png", 100);
    const std::shared_ptr<blobs::BlobUpload> two = rig.store->begin("image/png", 100);

    expectCode([&] {(void)rig.store->begin("image/png", 100);}, Code::StorageBlobBusy);
}

TEST_P(BlobLevels, ReadOnlyRefusesWrites) {
    std::string id;
    Rig rig(GetParam());

    if (GetParam() > 0) GTEST_SKIP() << "a sealed base is unsealed read-only by the opener: the same check";
    rig.start();
    id = rig.upload(tests::blobs::png(100)).blob.id;
    rig.service.reset();
    rig.store.reset();
    rig.worker->stop();
    rig.worker = std::make_unique<xnote::storage::BaseWorker>(rig.temp.getFolder(), true);
    rig.store = std::make_unique<blobs::BlobStore>(rig.temp.getFolder(), false);
    rig.service = std::make_unique<blobs::BlobService>(*rig.worker, *rig.store);
    expectCode([&] {(void)rig.upload(tests::blobs::png(100, 9));}, Code::StorageReadOnly);
    expectCode([&] {rig.service->remove(id);}, Code::StorageReadOnly);
    EXPECT_EQ(rig.read(rig.service->info(id), 0, 99).size(), 100u); // reads are allowed
}

/* ------------------------------- damage ------------------------------- */

TEST(BlobDamage, ATamperedRecordIsRefusedAndOnlyItsRange) {
    Rig rig(1);
    const std::vector<std::uint8_t> bytes = tests::blobs::png(3 * MIB + 100);

    rig.start();
    const blobs::Blob blob = rig.upload(bytes).blob;
    std::vector<std::uint8_t> file = tests::sealed::load(rig.file(blob.id));

    file[16 + xnote::crypto::RECORD_SIZE + 5000] ^= 0x01; // inside record 1
    tests::sealed::store(rig.file(blob.id), file);
    EXPECT_EQ(rig.read(blob, 0, MIB - 1).size(), MIB); // record 0 still opens
    expectCode([&] {(void)rig.read(blob, MIB, MIB);}, Code::StorageBlobDamaged);
    expectCode([&] {(void)rig.read(blob, 0, blob.size - 1);}, Code::StorageBlobDamaged);
    EXPECT_EQ(rig.read(blob, 2 * MIB, 2 * MIB + 10).size(), 11u);
}

TEST(BlobDamage, ATruncatedOrAppendedFileIsRefused) {
    for (const int level: {0, 1}) {
        Rig rig(level);
        const std::vector<std::uint8_t> bytes = tests::blobs::png(2 * MIB + 7);

        rig.start();
        const blobs::Blob blob = rig.upload(bytes).blob;
        std::vector<std::uint8_t> file = tests::sealed::load(rig.file(blob.id));

        file.resize(file.size() - (level == 0 ? 1 : xnote::crypto::RECORD_SIZE / 4));
        tests::sealed::store(rig.file(blob.id), file);
        expectCode([&] {(void)rig.read(blob, 0, 10);}, Code::StorageBlobDamaged);
        file.resize(file.size() + 50, 0);
        tests::sealed::store(rig.file(blob.id), file);
        expectCode([&] {(void)rig.read(blob, 0, 10);}, Code::StorageBlobDamaged);
    }
}

TEST(BlobDamage, AFileMovedToAnotherIdDoesNotOpen) {
    Rig rig(1);
    const std::vector<std::uint8_t> one = tests::blobs::png(5000, 1);
    const std::vector<std::uint8_t> two = tests::blobs::png(5000, 2);

    rig.start();
    const blobs::Blob a = rig.upload(one).blob;
    const blobs::Blob b = rig.upload(two).blob;

    std::filesystem::copy_file(rig.file(a.id), rig.file(b.id), std::filesystem::copy_options::overwrite_existing); // same size, valid records of another blob
    expectCode([&] {(void)rig.read(b, 0, 10);}, Code::StorageBlobDamaged);
    EXPECT_EQ(rig.read(a, 0, 4999), one);
}

TEST(BlobDamage, AMissingFileIsNotFound) {
    Rig rig(0);

    rig.start();
    const blobs::Blob blob = rig.upload(tests::blobs::png(100)).blob;

    std::filesystem::remove(rig.file(blob.id));
    expectCode([&] {(void)rig.read(blob, 0, 10);}, Code::StorageBlobNotFound);
}

/* ------------------------------- lock, keys ------------------------------- */

TEST(BlobLock, LockingInTheMiddleOfADownloadCutsIt) {
    Rig rig(1);
    const std::vector<std::uint8_t> bytes = tests::blobs::png(4 * MIB);
    std::size_t got = 0;

    rig.start();
    const blobs::Blob blob = rig.upload(bytes).blob;

    expectCode([&] {
        rig.service->read(blob, {0, blob.size - 1}, [&](const std::span<const std::uint8_t> piece) {
            got += piece.size();
            rig.store->close(); // the base is locked after the first record
        });
    }, Code::StorageBaseClosed);
    EXPECT_EQ(got, MIB);
    expectCode([&] {(void)rig.store->begin("image/png", 10);}, Code::StorageBaseClosed);
}

TEST(BlobLock, CloseStopsAnUploadInProgress) {
    Rig rig(1);
    const std::vector<std::uint8_t> bytes = tests::blobs::png(300000);

    rig.start();
    expectCode([&] {
        (void)rig.service->upload("image/png", bytes.size(), [&](const blobs::ByteConsumer& consume) {
            consume(std::span<const std::uint8_t>(bytes.data(), 100000));
            rig.store->close();
            consume(std::span<const std::uint8_t>(bytes.data() + 100000, 100000));
        });
    }, Code::StorageBaseClosed);
    EXPECT_EQ(files_in(rig.temp.getFolder()), 0u);
    for (const std::filesystem::directory_entry& entry: std::filesystem::directory_iterator(rig.temp.getFolder() / "blobs")) ADD_FAILURE() << "left: " << entry.path();
}

TEST(BlobLock, ASealedFileHoldsNoPlainText) {
    Rig rig(3);
    std::vector<std::uint8_t> bytes(3 * MIB, 'Z'); // a recognisable run

    rig.start();
    std::copy_n(tests::blobs::png(8).begin(), 8, bytes.begin());
    const blobs::Blob blob = rig.upload(bytes).blob;
    const std::vector<std::uint8_t> file = tests::sealed::load(rig.file(blob.id));

    EXPECT_EQ(std::search(file.begin(), file.end(), std::vector<std::uint8_t>(64, 'Z').begin(), std::vector<std::uint8_t>(64, 'Z').end()), file.end());
}

/* ------------------------------- padding ------------------------------- */

TEST(BlobPadding, PadmeValues) {
    EXPECT_EQ(blobs::BlobFile::padme(0), 0u);
    EXPECT_EQ(blobs::BlobFile::padme(1), 1u);
    EXPECT_EQ(blobs::BlobFile::padme(2), 2u);
    EXPECT_EQ(blobs::BlobFile::padme(9), 10u);
    EXPECT_EQ(blobs::BlobFile::padme(MIB), MIB);
    EXPECT_EQ(blobs::BlobFile::padme(MIB + 1), MIB + 32768); // crosses into a second record
    for (const std::uint64_t size: {std::uint64_t(100), std::uint64_t(5000), std::uint64_t(123456), MIB - 1, MIB + 12345, 50 * MIB + 3, 3000 * MIB + 1}) {
        const std::uint64_t padded = blobs::BlobFile::padme(size);

        EXPECT_GE(padded, size);
        EXPECT_LE(padded, size + size / 8) << size; // at most 12 %
        EXPECT_EQ(blobs::BlobFile::padme(padded), padded);
    }
}

TEST(BlobPadding, ARestrictedBaseHidesTheExactSizeAndAnEncryptedOneDoesNot) {
    Rig restricted(3);
    Rig encrypted(1);
    const std::size_t size = MIB + 1;
    const std::vector<std::uint8_t> bytes = tests::blobs::png(size);

    restricted.start();
    encrypted.start();
    const blobs::Blob a = restricted.upload(bytes).blob;
    const blobs::Blob b = encrypted.upload(bytes).blob;

    EXPECT_EQ(a.size, size); // the row keeps the true size
    EXPECT_EQ(std::filesystem::file_size(restricted.file(a.id)), blobs::BlobFile::fileSize(size, true, true));
    EXPECT_EQ(std::filesystem::file_size(restricted.file(a.id)), xnote::crypto::envelope::sealedSize(MIB + 32768)); // two records
    EXPECT_EQ(std::filesystem::file_size(encrypted.file(b.id)), xnote::crypto::envelope::sealedSize(size)); // known limit of level 1: the size leaks
    EXPECT_EQ(restricted.read(a, 0, size - 1), bytes);
    expectCode([&] {(void)restricted.read(a, 0, size);}, Code::StorageBlobRange); // the padding is never served
}

TEST(BlobPadding, SmallSizes) {
    Rig rig(3);

    rig.start();
    for (const std::size_t size: {std::size_t(8), std::size_t(9), std::size_t(15), std::size_t(17), std::size_t(1000)}) {
        const std::vector<std::uint8_t> bytes = tests::blobs::png(size, static_cast<std::uint8_t>(size));
        const blobs::Blob blob = rig.upload(bytes).blob;

        EXPECT_EQ(rig.read(blob, 0, size - 1), bytes) << size;
    }
}

/* ------------------------------- delete, references, sweep ------------------------------- */

TEST_P(BlobLevels, DeleteRemovesTheRowAndTheFile) {
    Rig rig(GetParam());

    rig.start();
    const blobs::Blob blob = rig.upload(tests::blobs::png(2000)).blob;

    rig.service->remove(blob.id);
    EXPECT_FALSE(std::filesystem::exists(rig.file(blob.id)));
    expectCode([&] {(void)rig.service->info(blob.id);}, Code::StorageBlobNotFound);
    expectCode([&] {rig.service->remove(blob.id);}, Code::StorageBlobNotFound);
    expectCode([&] {rig.service->remove("not an id");}, Code::StorageBlobNotFound);
    expectCode([&] {(void)rig.service->info("../../etc/passwd");}, Code::StorageBlobNotFound);
}

TEST_P(BlobLevels, ALiveRecordKeepsTheBlob) {
    Rig rig(GetParam());

    rig.start();
    const blobs::Blob blob = rig.upload(tests::blobs::png(2000)).blob;

    media_record(rig, "m1", blob.id);
    const std::string detail = expectCode([&] {rig.service->remove(blob.id);}, Code::StorageBlobInUse);

    EXPECT_NE(detail.find("m1"), std::string::npos);
    EXPECT_TRUE(std::filesystem::exists(rig.file(blob.id)));
    (void)rig.worker->submit([](xnote::storage::Repository& repository) {return repository.remove("media", "m1", 1, {"Ada example", false});}).get();
    rig.service->remove(blob.id); // a deleted record does not stop an explicit delete
    EXPECT_FALSE(std::filesystem::exists(rig.file(blob.id)));
}

TEST_P(BlobLevels, TheSweepKeepsWhatARecordOrARevisionMentions) {
    Rig rig(GetParam());

    rig.start();
    const blobs::Blob used = rig.upload(tests::blobs::png(2000, 1)).blob;
    const blobs::Blob old = rig.upload(tests::blobs::png(2000, 2)).blob;
    const blobs::Blob lost = rig.upload(tests::blobs::png(2000, 3)).blob;

    media_record(rig, "m1", old.id);
    (void)rig.worker->submit([&](xnote::storage::Repository& repository) { // the record now points at `used`: `old` stays in its first revision
        return repository.update("media", "m1", "{\"blob\":\"" + used.id + "\",\"type\":\"image\",\"title\":\"x\"}", 1, {"Ada example", false});
    }).get();
    (void)rig.worker->submitBase([&](xnote::storage::Base& base) { // age every row: the grace of the sweep
        xnote::storage::Statement statement(base.getHandle(), "UPDATE blobs SET created = created - 172800000");

        (void)statement.step();
    }).get();
    const blobs::SweepResult result = rig.service->sweep();

    EXPECT_EQ(result.blobs, 1u);
    EXPECT_EQ(result.bytes, 2000u);
    EXPECT_FALSE(std::filesystem::exists(rig.file(lost.id)));
    EXPECT_TRUE(std::filesystem::exists(rig.file(used.id)));
    EXPECT_TRUE(std::filesystem::exists(rig.file(old.id)));
    EXPECT_EQ(rig.service->usage().count, 2u);
}

TEST_P(BlobLevels, TheSweepLeavesYoungBlobsAlone) {
    Rig rig(GetParam());

    rig.start();
    const blobs::Blob fresh = rig.upload(tests::blobs::png(2000)).blob; // uploaded, its media record not yet created

    EXPECT_EQ(rig.service->sweep().blobs, 0u);
    EXPECT_TRUE(std::filesystem::exists(rig.file(fresh.id)));
}

TEST_P(BlobLevels, TheSweepRemovesOwnOrphanFilesAndPartFilesOnly) {
    Rig rig(GetParam());

    rig.start();
    const blobs::Blob blob = rig.upload(tests::blobs::png(2000)).blob;

    // an orphan of ours: its row is gone, its file stays
    (void)rig.worker->submitBase([&](xnote::storage::Base& base) {return blobs::BlobTable(base).remove(blob.id);}).get();
    age(rig.file(blob.id), 3);
    // a part file of a crashed upload, old
    const std::filesystem::path part = rig.temp.getFolder() / "blobs" / (std::string(32, 'a') + ".part");
    std::ofstream(part, std::ios::binary) << "half an upload";
    age(part, 3);
    // a foreign file: another region of a duress base, or noise (random bytes under a valid id)
    const std::filesystem::path foreign = rig.temp.getFolder() / "blobs" / std::string(32, 'b');
    std::ofstream(foreign, std::ios::binary) << std::string(5000, 'q');
    age(foreign, 3);
    // a young orphan: an upload that is publishing
    const std::filesystem::path young = rig.temp.getFolder() / "blobs" / std::string(32, 'c');
    std::ofstream(young, std::ios::binary) << std::string(5000, 'r');

    const blobs::SweepResult result = rig.service->sweep();

    EXPECT_EQ(result.blobs, 0u); // rows only: files of the folder are never counted
    EXPECT_FALSE(std::filesystem::exists(part));
    EXPECT_TRUE(std::filesystem::exists(young));
    if (GetParam() > 0) {
        EXPECT_FALSE(std::filesystem::exists(rig.file(blob.id))); // opens under our key: ours
        EXPECT_TRUE(std::filesystem::exists(foreign)); // does not: not ours, kept
    } else {
        EXPECT_FALSE(std::filesystem::exists(rig.file(blob.id)));
        EXPECT_FALSE(std::filesystem::exists(foreign)); // an Open base owns its whole folder
    }
}

TEST(BlobUsage, CountsTheRowsOfTheRegionOnly) {
    Rig rig(1);

    rig.start();
    EXPECT_EQ(rig.service->usage().count, 0u);
    (void)rig.upload(tests::blobs::png(1234, 1));
    (void)rig.upload(tests::blobs::png(4321, 2));
    std::ofstream(rig.temp.getFolder() / "blobs" / std::string(32, 'd'), std::ios::binary) << std::string(100000, 'x'); // a file that is not ours
    const blobs::Usage usage = rig.service->usage();

    EXPECT_EQ(usage.count, 2u);
    EXPECT_EQ(usage.bytes, 5555u);
    EXPECT_FALSE(usage.duress);
}

INSTANTIATE_TEST_SUITE_P(Levels, BlobLevels, ::testing::Values(0, 1, 3));
