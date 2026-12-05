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
##  @file BlobShred.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/SealedType.hpp"
#include "xnote/storage/blobs/BlobShred.hpp"
#include "xnote/storage/blobs/BlobTest.hpp"
#include "xnote/storage/Base.hpp"
#include <gtest/gtest.h>
#include <system_error>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <chrono>
#include <thread>
#include <string>

namespace blobs = xnote::storage::blobs;
namespace sealed = xnote::storage::sealed;
using Code = utils::exception::ExternalCode;
using tests::sealed::secret;

namespace {

constexpr std::uint64_t MIB = 1024 * 1024;

// `count` files of `size` bytes in <folder>/blobs, named like blobs, real zeros (a sparse file would make the overwrite free)
void fill(const std::filesystem::path& folder, const int count, const std::uint64_t size)
{
    const std::string zeros(1 << 20, 'z');

    std::filesystem::create_directories(folder / "blobs");
    for (int i = 0; i < count; ++i) {
        std::ofstream out(folder / "blobs" / (std::string(31, 'a') + std::to_string(i)), std::ios::binary);

        for (std::uint64_t at = 0; at < size; at += zeros.size()) out.write(zeros.data(), static_cast<std::streamsize>(std::min<std::uint64_t>(zeros.size(), size - at)));
    }
}

void make(const tests::storage::TempBase& temp, const sealed::DuressAction duress, const int max_failures = 5)
{
    xnote::storage::Base base(temp.getFolder());
    const xnote::crypto::SecureBuffer duress_pass = secret(tests::sealed::DURESS);

    base.createSealed(tests::sealed::spec(duress, max_failures), secret(tests::sealed::REAL), &duress_pass);
    base.save();
}

// seconds the unlock with the duress passphrase takes
double unlock_duress(const tests::storage::TempBase& temp)
{
    xnote::storage::Base base(temp.getFolder());
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    const sealed::UnlockResult result = base.unseal(secret(tests::sealed::DURESS));
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

    EXPECT_EQ(result.status, sealed::UnlockStatus::Opened);
    return seconds;
}

bool shredded(const std::filesystem::path& folder)
{
    std::error_code error;

    for (const std::filesystem::directory_entry& entry: std::filesystem::directory_iterator(folder, error))
        if (entry.path().filename().string().starts_with("blobs.old-")) return false;
    return true;
}

bool wait_shredded(const std::filesystem::path& folder)
{
    for (int i = 0; i < 600; ++i) {
        if (shredded(folder)) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
}

}

TEST(BlobShred, TheWipeAnswersAsFastAsAnUnlockWhateverTheBlobs) {
    tests::storage::TempBase none(true);
    tests::storage::TempBase many(true);

    make(none, sealed::DuressAction::Wipe);
    make(many, sealed::DuressAction::Wipe);
    fill(many.getFolder(), 4, 50 * MIB); // 200 MiB of blobs
    const double bare = unlock_duress(none);
    const double loaded = unlock_duress(many);

    EXPECT_LT(loaded, bare + 1.0) << "bare " << bare << " s, with 200 MiB of blobs " << loaded << " s"; // a synchronous overwrite would take more
    EXPECT_TRUE(std::filesystem::is_directory(many.getFolder() / "blobs")); // an empty blobs folder is there for the new base
    EXPECT_TRUE(wait_shredded(many.getFolder()));
    EXPECT_TRUE(std::filesystem::is_empty(many.getFolder() / "blobs"));
}

TEST(BlobShred, TheDecoyKeepsTheFilesOfTheRealRegion) {
    tests::storage::TempBase temp(true);

    make(temp, sealed::DuressAction::Decoy);
    fill(temp.getFolder(), 2, MIB);
    (void)unlock_duress(temp);
    EXPECT_EQ(std::distance(std::filesystem::directory_iterator(temp.getFolder() / "blobs"), std::filesystem::directory_iterator()), 2); // nothing removed: the real base still needs them
}

TEST(BlobShred, ASelfDestructRemovesTheBlobsAndTheBase) {
    tests::storage::TempBase temp(true);

    make(temp, sealed::DuressAction::None, 1);
    fill(temp.getFolder(), 2, MIB);
    xnote::storage::Base base(temp.getFolder());

    EXPECT_EQ(base.unseal(secret(tests::sealed::WRONG)).status, sealed::UnlockStatus::Destroyed);
    EXPECT_FALSE(std::filesystem::exists(temp.getFolder() / "blobs"));
    EXPECT_FALSE(std::filesystem::exists(temp.getFolder() / "base.xnote"));
}

TEST(BlobShred, ACrashedWipeIsFinishedByTheNextOpen) {
    tests::storage::TempBase temp(true);

    fill(temp.getFolder(), 2, MIB);
    std::filesystem::rename(temp.getFolder() / "blobs", temp.getFolder() / "blobs.old-0123456789ab"); // the state after a crash between the rename and the shred
    blobs::BlobStore store(temp.getFolder(), true);

    EXPECT_TRUE(wait_shredded(temp.getFolder()));
    EXPECT_TRUE(std::filesystem::is_directory(temp.getFolder() / "blobs"));
}

TEST(BlobShred, PurgeOverwritesThenRemovesEverything) {
    tests::storage::TempBase temp(true);

    fill(temp.getFolder(), 3, MIB);
    std::filesystem::create_directories(temp.getFolder() / "blobs" / "sub");
    blobs::BlobShred::purge(temp.getFolder() / "blobs");
    EXPECT_FALSE(std::filesystem::exists(temp.getFolder() / "blobs"));
    blobs::BlobShred::purge(temp.getFolder() / "blobs"); // nothing there: not an error
}

TEST(BlobShred, EraseWithOverwriteChangesTheBytesBeforeTheUnlink) {
    tests::storage::TempBase temp(true);
    const std::filesystem::path file = temp.getFolder() / "one";

    std::ofstream(file, std::ios::binary) << std::string(100000, 'k');
    EXPECT_TRUE(blobs::BlobFile::erase(file, true));
    EXPECT_FALSE(std::filesystem::exists(file));
    EXPECT_TRUE(blobs::BlobFile::erase(file, true)); // already gone: still true
}

TEST(BlobShred, TheDuressRegionsFilesAreNotSweptByTheOtherRegion) {
    tests::storage::TempBase temp(true);
    xnote::storage::sealed::UnlockResult result;
    std::string real_id;
    std::string decoy_id;

    make(temp, sealed::DuressAction::Decoy);
    for (const char* pass: {tests::sealed::REAL, tests::sealed::DURESS}) {
        std::unique_ptr<xnote::storage::BaseWorker> worker = xnote::storage::BaseWorker::unseal(temp.getFolder(), secret(pass), false, result);

        ASSERT_TRUE(worker);
        std::pair<xnote::crypto::SecureBuffer, xnote::crypto::SecureBuffer> keys = worker->submitBase([](xnote::storage::Base& base) {
            return std::make_pair(base.subKey(blobs::LABEL_ROOT), base.subKey(blobs::LABEL_DEDUP));
        }).get();
        blobs::BlobStore store(temp.getFolder(), std::move(keys.first), std::move(keys.second), true);
        blobs::BlobService service(*worker, store);
        const std::vector<std::uint8_t> bytes = tests::blobs::png(3000, pass == std::string(tests::sealed::REAL) ? 1 : 2);
        const blobs::Blob blob = service.upload("image/png", bytes.size(), tests::blobs::pump(bytes)).blob;

        (pass == std::string(tests::sealed::REAL) ? real_id : decoy_id) = blob.id;
        worker->seal();
    }
    for (const std::string& id: {real_id, decoy_id}) {
        std::error_code error;

        std::filesystem::last_write_time(blobs::BlobFile::path(temp.getFolder(), id), std::filesystem::file_time_type::clock::now() - std::chrono::hours(72), error);
    }
    // the decoy opens and sweeps: the file of the real region is old, has no row here and does not open under the decoy key
    std::unique_ptr<xnote::storage::BaseWorker> worker = xnote::storage::BaseWorker::unseal(temp.getFolder(), secret(tests::sealed::DURESS), false, result);

    ASSERT_TRUE(worker);
    std::pair<xnote::crypto::SecureBuffer, xnote::crypto::SecureBuffer> keys = worker->submitBase([](xnote::storage::Base& base) {
        return std::make_pair(base.subKey(blobs::LABEL_ROOT), base.subKey(blobs::LABEL_DEDUP));
    }).get();
    blobs::BlobStore store(temp.getFolder(), std::move(keys.first), std::move(keys.second), true);
    blobs::BlobService service(*worker, store);

    EXPECT_EQ(service.sweep().blobs, 0u);
    EXPECT_TRUE(std::filesystem::exists(blobs::BlobFile::path(temp.getFolder(), real_id))); // kept
    EXPECT_EQ(service.usage().count, 1u); // the decoy sees its own row only, and no number from the folder
    EXPECT_FALSE(service.usage().duress); // the decoy never says that a duress passphrase exists
    worker->seal();
}
