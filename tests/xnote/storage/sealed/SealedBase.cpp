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
##  @file SealedBase.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/SealedTest.hpp"
#include "xnote/storage/sealed/SealedFile.hpp"
#include "xnote/storage/sealed/SealedType.hpp"
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/storage/TempBase.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/storage/Sql.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <optional>
#include <future>
#include <thread>
#include <chrono>
#include <memory>
#include <string>
#include <vector>

namespace sealed = xnote::storage::sealed;
using tests::sealed::secret;

#define TEST_WAIT std::chrono::seconds(10) // a job never takes that long: more is a deadlock

/* ------------------------------- helpers ------------------------------- */

namespace {

template<typename T>
T wait(std::future<T>& future)
{
    if (future.wait_for(TEST_WAIT) != std::future_status::ready) {
        ADD_FAILURE() << "the worker did not answer";
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSql, "timeout");
    }
    return future.get();
}

std::string meta(const xnote::storage::Base& base, const std::string& key)
{
    xnote::storage::Statement statement(base.getHandle(), "SELECT value FROM meta WHERE key = ?1");

    statement.bind(1, key);
    return statement.step() ? statement.text(0) : std::string("<none>");
}

void write_page(xnote::storage::Base& base, const std::string& id)
{
    xnote::storage::Repository repository(base);

    (void)repository.create("pages", "{\"title\":\"x\"}", {"Ada example", false}, id);
}

bool has_page(xnote::storage::Base& base, const std::string& id)
{
    xnote::storage::Repository repository(base);

    return repository.get("pages", id).has_value();
}

// A new sealed base in temp, closed
void make(const tests::storage::TempBase& temp, const sealed::DuressAction duress = sealed::DuressAction::None, const int max_failures = 5)
{
    xnote::storage::Base base(temp.getFolder());
    const xnote::crypto::SecureBuffer duress_pass = secret(tests::sealed::DURESS);

    base.createSealed(tests::sealed::spec(duress, max_failures), secret(tests::sealed::REAL), &duress_pass);
    write_page(base, "real-page");
    base.save();
}

}

/* ------------------------------- Base ------------------------------- */

TEST(SealedBase, CreateSaveUnseal) {
    tests::storage::TempBase temp(true);

    make(temp);
    xnote::storage::Base base(temp.getFolder());
    const sealed::UnlockResult result = base.unseal(secret(tests::sealed::REAL));

    ASSERT_EQ(result.status, sealed::UnlockStatus::Opened);
    EXPECT_EQ(base.getKind(), xnote::storage::BaseKind::Sealed);
    EXPECT_EQ(base.getMode(), xnote::storage::Mode::Profiler);
    EXPECT_EQ(base.getName(), "Real example");
    EXPECT_EQ(base.getLevel(), 3);
    EXPECT_EQ(meta(base, "owner"), "Ada example");
    EXPECT_EQ(meta(base, "duress"), "none");
    EXPECT_EQ(meta(base, "alias"), "<none>"); // clear fields: the header only
    EXPECT_TRUE(has_page(base, "real-page"));
    EXPECT_FALSE(base.isDirty());
    EXPECT_EQ(base.getSealed()->getHeader().alias, "work-example");
    EXPECT_FALSE(std::filesystem::exists(temp.getFolder() / "base.xnote-wal")); // nothing in clear beside the file
}

TEST(SealedBase, DirtyAfterAWriteOnly) {
    tests::storage::TempBase temp(true);
    std::vector<std::uint8_t> before;

    make(temp);
    before = tests::sealed::load(temp.getFolder() / "base.xnote");
    {
        xnote::storage::Base base(temp.getFolder());

        ASSERT_EQ(base.unseal(secret(tests::sealed::REAL)).status, sealed::UnlockStatus::Opened);
        before = tests::sealed::load(temp.getFolder() / "base.xnote");
        base.save(); // clean: nothing written
        EXPECT_EQ(tests::sealed::load(temp.getFolder() / "base.xnote"), before);
        write_page(base, "second-page");
        EXPECT_TRUE(base.isDirty());
        base.close(); // no save
    }
    xnote::storage::Base base(temp.getFolder());

    ASSERT_EQ(base.unseal(secret(tests::sealed::REAL)).status, sealed::UnlockStatus::Opened);
    EXPECT_FALSE(has_page(base, "second-page"));
}

TEST(SealedBase, OpenAndUnsealCheckTheKind) {
    tests::storage::TempBase open;
    tests::storage::TempBase temp(true);

    make(temp);
    xnote::storage::Base sealed_base(temp.getFolder());
    xnote::storage::Base open_base(open.getFolder());

    tests::storage::expectCode([&](void) {sealed_base.open();}, utils::exception::ExternalCode::StorageBaseLocked);
    tests::storage::expectCode([&](void) {(void)open_base.unseal(secret(tests::sealed::REAL));}, utils::exception::ExternalCode::StorageNotSealed);
    tests::storage::expectCode([&](void) {open_base.setListing("a-example", "", 0);}, utils::exception::ExternalCode::StorageNotSealed);
}

TEST(SealedBase, UnsealHoldsTheLock) {
    tests::storage::TempBase temp(true);

    make(temp);
    xnote::storage::Base first(temp.getFolder());
    xnote::storage::Base second(temp.getFolder());

    ASSERT_EQ(first.unseal(secret(tests::sealed::REAL)).status, sealed::UnlockStatus::Opened);
    tests::storage::expectCode([&](void) {(void)second.unseal(secret(tests::sealed::WRONG));}, utils::exception::ExternalCode::StorageBaseLocked);
    EXPECT_EQ(sealed::SealedFile::probe(temp.getFolder()).counter.failures, 0u); // refused before the counter
}

TEST(SealedBase, DecoyKnowsNothing) {
    tests::storage::TempBase temp(true);

    make(temp, sealed::DuressAction::Decoy);
    {
        xnote::storage::Base base(temp.getFolder());

        ASSERT_EQ(base.unseal(secret(tests::sealed::DURESS)).status, sealed::UnlockStatus::Opened);
        EXPECT_EQ(meta(base, "duress"), "none");
        EXPECT_EQ(meta(base, "name"), "Real example");
        EXPECT_EQ(base.getLevel(), 3);
        EXPECT_FALSE(has_page(base, "real-page"));
        write_page(base, "decoy-page");
        base.save();
    }
    {
        xnote::storage::Base base(temp.getFolder());

        ASSERT_EQ(base.unseal(secret(tests::sealed::REAL)).status, sealed::UnlockStatus::Opened);
        EXPECT_EQ(meta(base, "duress"), "decoy");
        EXPECT_TRUE(has_page(base, "real-page"));
        EXPECT_FALSE(has_page(base, "decoy-page"));
        base.setListing("renamed-example", "Renamed example", 3);
        EXPECT_TRUE(base.isDirty());
        base.save();
    }
    xnote::storage::Base base(temp.getFolder());

    ASSERT_EQ(base.unseal(secret(tests::sealed::DURESS)).status, sealed::UnlockStatus::Opened);
    EXPECT_TRUE(has_page(base, "decoy-page"));
    EXPECT_EQ(meta(base, "alias"), "<none>");
    EXPECT_EQ(base.getSealed()->getHeader().alias, "renamed-example"); // one header for both, nothing to compare
}

TEST(SealedBase, DuressWipeOpensTheEmptyBase) {
    tests::storage::TempBase temp(true);

    make(temp, sealed::DuressAction::Wipe);
    {
        xnote::storage::Base base(temp.getFolder());

        ASSERT_EQ(base.unseal(secret(tests::sealed::DURESS)).status, sealed::UnlockStatus::Opened);
        EXPECT_EQ(base.getName(), "Real example");
        EXPECT_EQ(meta(base, "duress"), "none");
        EXPECT_FALSE(has_page(base, "real-page"));
        write_page(base, "after-page");
        base.save();
    }
    xnote::storage::Base base(temp.getFolder());

    EXPECT_EQ(base.unseal(secret(tests::sealed::REAL)).status, sealed::UnlockStatus::WrongPassphrase);
}

TEST(SealedBase, ReadOnlyNeverSaves) {
    tests::storage::TempBase temp(true);
    std::vector<std::uint8_t> before;

    make(temp);
    xnote::storage::Base base(temp.getFolder());

    ASSERT_EQ(base.unseal(secret(tests::sealed::REAL), true).status, sealed::UnlockStatus::Opened);
    EXPECT_TRUE(base.isReadOnly());
    EXPECT_TRUE(has_page(base, "real-page"));
    tests::storage::expectCode([&](void) {write_page(base, "refused");}, utils::exception::ExternalCode::StorageReadOnly);
    tests::storage::expectCode([&](void) {base.setListing("a-example", "", 0);}, utils::exception::ExternalCode::StorageReadOnly);
    before = tests::sealed::load(temp.getFolder() / "base.xnote");
    base.save();
    EXPECT_EQ(tests::sealed::load(temp.getFolder() / "base.xnote"), before);
}

TEST(SealedBase, DestroyedRemovesTheFolder) {
    tests::storage::TempBase temp(true);
    sealed::UnlockResult result;

    make(temp, sealed::DuressAction::None, 1);
    xnote::storage::Base base(temp.getFolder());

    result = base.unseal(secret(tests::sealed::WRONG));
    EXPECT_EQ(result.status, sealed::UnlockStatus::Destroyed);
    EXPECT_FALSE(base.isOpen());
    EXPECT_FALSE(std::filesystem::exists(temp.getFolder()));
}

/* ------------------------------- BaseWorker ------------------------------- */

TEST(SealedWorker, WrongPassphraseGivesNoWorker) {
    tests::storage::TempBase temp(true);
    sealed::UnlockResult result;

    make(temp);
    EXPECT_EQ(xnote::storage::BaseWorker::unseal(temp.getFolder(), secret(tests::sealed::WRONG), false, result), nullptr);
    EXPECT_EQ(result.status, sealed::UnlockStatus::WrongPassphrase);
    EXPECT_EQ(result.remaining, 4);

    std::unique_ptr<xnote::storage::BaseWorker> worker = xnote::storage::BaseWorker::unseal(temp.getFolder(), secret(tests::sealed::REAL), false, result); // the lock was released

    ASSERT_NE(worker, nullptr);
    EXPECT_EQ(result.status, sealed::UnlockStatus::Opened);
}

TEST(SealedWorker, SavesAfterTheWindowAndOnSeal) {
    tests::storage::TempBase temp(true);
    const xnote::crypto::SecureBuffer passphrase = secret(tests::sealed::REAL);
    std::unique_ptr<xnote::storage::BaseWorker> worker = xnote::storage::BaseWorker::createSealed(temp.getFolder(), tests::sealed::spec(), passphrase, nullptr);
    const std::vector<std::uint8_t> created = tests::sealed::load(temp.getFolder() / "base.xnote");
    std::future<void> done = worker->submit([](xnote::storage::Repository& repository) {(void)repository.create("pages", "{}", {"Ada example", false}, "one");});
    std::vector<std::uint8_t> saved;

    (void)wait(done);
    for (int i = 0; i < 200 && saved.empty(); ++i) { // 250 ms window, 10 s at most (slow runners, a failed save tried again)
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if (tests::sealed::load(temp.getFolder() / "base.xnote") != created)
            saved = tests::sealed::load(temp.getFolder() / "base.xnote");
    }
    EXPECT_FALSE(saved.empty());
    done = worker->submit([](xnote::storage::Repository& repository) {(void)repository.create("pages", "{}", {"Ada example", false}, "two");});
    (void)wait(done);
    worker->seal(); // saves now
    worker.reset();

    xnote::storage::Base base(temp.getFolder());

    ASSERT_EQ(base.unseal(passphrase).status, sealed::UnlockStatus::Opened);
    EXPECT_TRUE(has_page(base, "one"));
    EXPECT_TRUE(has_page(base, "two"));
}

TEST(SealedWorker, FlushWaitsForTheFile) {
    tests::storage::TempBase temp(true);
    const xnote::crypto::SecureBuffer passphrase = secret(tests::sealed::REAL);
    std::unique_ptr<xnote::storage::BaseWorker> worker = xnote::storage::BaseWorker::createSealed(temp.getFolder(), tests::sealed::spec(), passphrase, nullptr);
    const std::vector<std::uint8_t> created = tests::sealed::load(temp.getFolder() / "base.xnote");
    std::future<void> done = worker->submit([](xnote::storage::Repository& repository) {(void)repository.create("pages", "{}", {"Ada example", false}, "one");});
    std::future<void> saved = worker->flush();

    (void)wait(done);
    (void)wait(saved);
    EXPECT_NE(tests::sealed::load(temp.getFolder() / "base.xnote"), created); // no sleep: on disk once flush() is ready
    EXPECT_FALSE(worker->isSaveFailed());
}

TEST(SealedWorker, FlushTellsAFailedSaveThenTheNextOne) {
    tests::storage::TempBase temp(true);
    const xnote::crypto::SecureBuffer passphrase = secret(tests::sealed::REAL);
    std::unique_ptr<xnote::storage::BaseWorker> worker = xnote::storage::BaseWorker::createSealed(temp.getFolder(), tests::sealed::spec(), passphrase, nullptr);

    std::filesystem::create_directories(temp.getFolder() / "base.xnote.tmp" / "in-the-way"); // the save cannot create its file
    std::future<void> done = worker->submit([](xnote::storage::Repository& repository) {(void)repository.create("pages", "{}", {"Ada example", false}, "one");});
    std::future<void> saved = worker->flush();

    (void)wait(done);
    EXPECT_ANY_THROW(saved.get());
    EXPECT_TRUE(worker->isSaveFailed());
    std::filesystem::remove_all(temp.getFolder() / "base.xnote.tmp");
    saved = worker->flush(); // tried at once, no backoff
    (void)wait(saved);
    EXPECT_FALSE(worker->isSaveFailed());
    worker->seal();
    worker.reset();

    xnote::storage::Base base(temp.getFolder());

    ASSERT_EQ(base.unseal(passphrase).status, sealed::UnlockStatus::Opened);
    EXPECT_TRUE(has_page(base, "one"));
}

TEST(SealedWorker, SetListingIsSaved) {
    tests::storage::TempBase temp(true);
    sealed::UnlockResult result;

    make(temp);
    std::unique_ptr<xnote::storage::BaseWorker> worker = xnote::storage::BaseWorker::unseal(temp.getFolder(), secret(tests::sealed::REAL), false, result);
    ASSERT_NE(worker, nullptr);
    std::future<void> done = worker->setListing("renamed-example", "", 7);

    (void)wait(done);
    worker->seal();
    EXPECT_EQ(sealed::SealedFile::probe(temp.getFolder()).alias, "renamed-example");
    EXPECT_EQ(sealed::SealedFile::probe(temp.getFolder()).maxFailures, 7);
}

TEST(SealedWorker, WipeCancelsAndNeverSaves) {
    tests::storage::TempBase temp(true);
    sealed::UnlockResult result;
    std::promise<void> running;
    std::promise<void> gate;
    std::shared_future<void> opened = gate.get_future().share();
    std::vector<std::uint8_t> before;
    bool closed = false;

    make(temp);
    std::unique_ptr<xnote::storage::BaseWorker> worker = xnote::storage::BaseWorker::unseal(temp.getFolder(), secret(tests::sealed::REAL), false, result);
    ASSERT_NE(worker, nullptr);
    before = tests::sealed::load(temp.getFolder() / "base.xnote");
    std::future<void> first = worker->submit([&running, opened](xnote::storage::Repository& repository) {
        running.set_value();
        opened.wait();
        (void)repository.create("pages", "{}", {"Ada example", false}, "lost");
    });

    running.get_future().wait(); // the first job holds the worker: no timing assumption
    std::future<void> second = worker->submit([](xnote::storage::Repository& repository) {(void)repository.create("pages", "{}", {"Ada example", false}, "never");});
    std::thread panic([&worker](void) {worker->wipe();});

    for (int i = 0; i < 10000 && !closed; ++i) { // the wipe is under way once a new job is refused (10 s at most)
        try {
            (void)worker->submit([](xnote::storage::Repository& repository) {(void)repository;});
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        } catch (const utils::exception::IException& e) {
            closed = e.getCode() == static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::StorageBaseClosed);
        }
    }
    gate.set_value();
    panic.join();
    EXPECT_TRUE(closed);
    EXPECT_NO_THROW(wait(first)); // already running: it ends
    tests::storage::expectCode([&](void) {wait(second);}, utils::exception::ExternalCode::StorageBaseClosed);
    EXPECT_FALSE(worker->getBase().isOpen());
    EXPECT_EQ(tests::sealed::load(temp.getFolder() / "base.xnote"), before); // no save
}
