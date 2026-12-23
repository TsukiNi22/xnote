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
##  @file BaseOpener.cpp

File Description:
##  Unit tests of the real opener: Open and sealed bases on temporary folders, with a fast Argon2id
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/core/base/BaseOpener.hpp"
#include "xnote/install/InstallType.hpp"
#include "xnote/crypto/SecureBuffer.hpp"
#include "xnote/storage/StorageType.hpp"
#include "xnote/api/IRecordStore.hpp"
#include "tools/ExpectCode.hpp"
#include "tools/TempDir.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <optional>
#include <fstream>
#include <cstdint>
#include <string>
#include <span>

using Code = utils::exception::ExternalCode;
using xnote::install::UnlockStatus;

namespace {

constexpr xnote::crypto::Argon2Params FAST = {256, 1, 1}; // tests only

xnote::crypto::SecureBuffer secret(const std::string& text)
{
    return xnote::crypto::SecureBuffer::from(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
}

xnote::install::CreateSpec sealedSpec(const int maxFailures = 5, const std::string& duress = "")
{
    xnote::install::CreateSpec spec;

    spec.mode = "profiler";
    spec.level = XNOTE_LEVEL_RESTRICTED;
    spec.name = "Case example";
    spec.owner = "Ana Example";
    spec.alias = "Otter";
    spec.maxFailures = maxFailures;
    spec.duressAction = duress;
    return spec;
}

xnote::install::BaseEntry entryOf(const std::filesystem::path& folder)
{
    xnote::install::BaseEntry entry;

    entry.folder = folder;
    return entry;
}

class OpenerTest: public ::testing::Test {
    protected:
        tests::tools::TempDir _root;
        xnote::core::BaseOpener _opener{FAST};

        // A record written and read back through the store
        static void put(xnote::api::IRecordStore& store, const std::string& id)
        {
            (void)store.create("notes", id, R"({"title":"fake text"})", xnote::storage::Author{});
        }
};

} // namespace

/* ------------------------------- probe ------------------------------- */

TEST_F(OpenerTest, ProbeSaysNothingOfAFolderThatIsNotABase) {
    std::filesystem::create_directories(this->_root / "empty");
    EXPECT_FALSE(this->_opener.probe(this->_root / "empty").has_value());
    EXPECT_FALSE(this->_opener.probe(this->_root / "missing").has_value());
}

TEST_F(OpenerTest, ProbeReadsTheMetaOfAnOpenBase) {
    xnote::install::CreateSpec spec;

    spec.mode = "notebook";
    spec.name = "Trip notes";
    spec.owner = "Ana Example";
    std::filesystem::create_directories(this->_root / "trip");
    (void)this->_opener.create(this->_root / "trip", spec, secret(""), nullptr);
    this->_opener.lock(entryOf(this->_root / "trip"));

    const std::optional<xnote::install::BaseEntry> entry = this->_opener.probe(this->_root / "trip");

    ASSERT_TRUE(entry.has_value());
    EXPECT_EQ(entry->kind, "open");
    EXPECT_EQ(entry->mode, "notebook");
    EXPECT_EQ(entry->level, 0);
    EXPECT_EQ(entry->alias, "Trip notes");
    EXPECT_EQ(entry->name, "Trip notes");
    EXPECT_EQ(entry->owner, "Ana Example");
    EXPECT_EQ(entry->created.size(), 10u); // 2026-12-05
    EXPECT_FALSE(entry->locked);
}

TEST_F(OpenerTest, ProbeShowsOnlyTheClearPartOfASealedBase) {
    std::filesystem::create_directories(this->_root / "b-1");
    xnote::install::CreateSpec spec = sealedSpec();

    spec.displayName = "Field notes";
    (void)this->_opener.create(this->_root / "b-1", spec, secret("fake passphrase one"), nullptr);
    this->_opener.lock(entryOf(this->_root / "b-1"));

    const std::optional<xnote::install::BaseEntry> entry = this->_opener.probe(this->_root / "b-1");

    ASSERT_TRUE(entry.has_value());
    EXPECT_EQ(entry->kind, "sealed");
    EXPECT_EQ(entry->level, XNOTE_LEVEL_RESTRICTED);
    EXPECT_EQ(entry->alias, "Otter");
    EXPECT_EQ(entry->displayName, "Field notes");
    EXPECT_EQ(entry->mode, "profiler");
    EXPECT_TRUE(entry->locked);
    EXPECT_TRUE(entry->name.empty());
    EXPECT_TRUE(entry->owner.empty());
}

/* ------------------------------- create, open ------------------------------- */

TEST_F(OpenerTest, CreateAnOpenBaseOfLevelTwoKeepsTheLevelAndTheOwner) {
    xnote::install::CreateSpec spec;

    spec.mode = "profiler";
    spec.level = XNOTE_LEVEL_SENSITIVE;
    spec.name = "Case example";
    spec.owner = "Ana Example";
    std::filesystem::create_directories(this->_root / "case");
    const xnote::install::OpenedBase opened = this->_opener.create(this->_root / "case", spec, secret(""), nullptr);

    ASSERT_NE(opened.store, nullptr);
    EXPECT_EQ(opened.entry.name, "Case example");
    EXPECT_EQ(opened.entry.owner, "Ana Example");
    put(*opened.store, "r1");
    this->_opener.lock(entryOf(this->_root / "case"));
    EXPECT_EQ(this->_opener.probe(this->_root / "case")->level, XNOTE_LEVEL_SENSITIVE);
}

TEST_F(OpenerTest, CreateRefusesAnUnknownMode) {
    xnote::install::CreateSpec spec;

    spec.mode = "diary";
    spec.name = "x";
    std::filesystem::create_directories(this->_root / "x");
    tests::tools::expectCode([&]() {(void)this->_opener.create(this->_root / "x", spec, secret(""), nullptr);}, Code::StorageInvalidSpec);
}

TEST_F(OpenerTest, OpenAnOpenBaseReadOnlyRefusesTheWrites) {
    xnote::install::CreateSpec spec;

    spec.mode = "profiler";
    spec.name = "Case example";
    std::filesystem::create_directories(this->_root / "case");
    (void)this->_opener.create(this->_root / "case", spec, secret(""), nullptr);
    this->_opener.lock(entryOf(this->_root / "case"));

    const xnote::install::OpenedBase opened = this->_opener.open(entryOf(this->_root / "case"), true);

    EXPECT_TRUE(opened.entry.readOnly);
    tests::tools::expectCode([&]() {put(*opened.store, "r1");}, Code::StorageReadOnly);
}

TEST_F(OpenerTest, OpenTwiceIsRefusedByTheLockOfTheFolder) {
    xnote::install::CreateSpec spec;

    spec.mode = "profiler";
    spec.name = "Case example";
    std::filesystem::create_directories(this->_root / "case");
    (void)this->_opener.create(this->_root / "case", spec, secret(""), nullptr);
    tests::tools::expectCode([&]() {(void)this->_opener.open(entryOf(this->_root / "case"), false);}, Code::StorageBaseLocked);
}

/* ------------------------------- unlock, lock ------------------------------- */

TEST_F(OpenerTest, ASealedBaseKeepsItsRecordsAcrossALockAndAnUnlock) {
    std::filesystem::create_directories(this->_root / "b-1");
    const xnote::install::OpenedBase created = this->_opener.create(this->_root / "b-1", sealedSpec(), secret("fake passphrase one"), nullptr);

    EXPECT_EQ(created.entry.name, "Case example");
    EXPECT_EQ(created.entry.owner, "Ana Example");
    EXPECT_EQ(created.entry.created.size(), 10u);
    put(*created.store, "r1");
    this->_opener.lock(entryOf(this->_root / "b-1"));
    tests::tools::expectCode([&]() {put(*created.store, "r2");}, Code::StorageBaseClosed); // the late request never touches freed memory

    const xnote::install::UnlockOutcome outcome = this->_opener.unlock(entryOf(this->_root / "b-1"), secret("fake passphrase one"), false);

    ASSERT_EQ(outcome.status, UnlockStatus::Opened);
    ASSERT_NE(outcome.opened.store, nullptr);
    EXPECT_EQ(outcome.opened.entry.name, "Case example");
    EXPECT_TRUE(outcome.opened.store->get("notes", "r1").has_value());
}

TEST_F(OpenerTest, AWrongPassphraseIsAnOutcomeWithTheAttemptsLeft) {
    std::filesystem::create_directories(this->_root / "b-1");
    (void)this->_opener.create(this->_root / "b-1", sealedSpec(3), secret("fake passphrase one"), nullptr);
    this->_opener.lock(entryOf(this->_root / "b-1"));

    const xnote::install::UnlockOutcome first = this->_opener.unlock(entryOf(this->_root / "b-1"), secret("fake wrong passphrase"), false);

    EXPECT_EQ(first.status, UnlockStatus::WrongPassphrase);
    ASSERT_TRUE(first.remaining.has_value());
    EXPECT_EQ(*first.remaining, 2);
    EXPECT_EQ(first.opened.store, nullptr);
    EXPECT_EQ(this->_opener.unlock(entryOf(this->_root / "b-1"), secret("fake wrong passphrase"), false).remaining, 1);
}

TEST_F(OpenerTest, TheSelfDestructRemovesTheFolderOnThatAttempt) {
    std::filesystem::create_directories(this->_root / "b-1");
    (void)this->_opener.create(this->_root / "b-1", sealedSpec(2), secret("fake passphrase one"), nullptr);
    this->_opener.lock(entryOf(this->_root / "b-1"));
    EXPECT_EQ(this->_opener.unlock(entryOf(this->_root / "b-1"), secret("fake wrong passphrase"), false).status, UnlockStatus::WrongPassphrase);
    EXPECT_EQ(this->_opener.unlock(entryOf(this->_root / "b-1"), secret("fake wrong passphrase"), false).status, UnlockStatus::Destroyed);
    EXPECT_FALSE(std::filesystem::exists(this->_root / "b-1"));
}

TEST_F(OpenerTest, ADestroyedBaseLeavesNoUnknownFileBehind) {
    std::filesystem::create_directories(this->_root / "b-1");
    (void)this->_opener.create(this->_root / "b-1", sealedSpec(1), secret("fake passphrase one"), nullptr);
    this->_opener.lock(entryOf(this->_root / "b-1"));
    std::ofstream(this->_root / "b-1" / "stray.bin") << "left over";
    EXPECT_EQ(this->_opener.unlock(entryOf(this->_root / "b-1"), secret("fake wrong passphrase"), false).status, UnlockStatus::Destroyed);
    EXPECT_FALSE(std::filesystem::exists(this->_root / "b-1"));
}

TEST_F(OpenerTest, TheDuressPassphraseOpensTheDecoyLikeTheRealOne) {
    std::filesystem::create_directories(this->_root / "b-1");
    const xnote::crypto::SecureBuffer duress = secret("fake duress passphrase");
    const xnote::install::OpenedBase created = this->_opener.create(this->_root / "b-1", sealedSpec(5, "decoy"), secret("fake passphrase one"), &duress);

    put(*created.store, "real");
    this->_opener.lock(entryOf(this->_root / "b-1"));

    const xnote::install::UnlockOutcome outcome = this->_opener.unlock(entryOf(this->_root / "b-1"), secret("fake duress passphrase"), false);

    ASSERT_EQ(outcome.status, UnlockStatus::Opened);
    EXPECT_FALSE(outcome.opened.store->get("notes", "real").has_value()); // the decoy knows nothing of the real records
}

TEST_F(OpenerTest, UnlockOfAnOpenBaseIsRefusedByTheStorage) {
    xnote::install::CreateSpec spec;

    spec.mode = "profiler";
    spec.name = "Case example";
    std::filesystem::create_directories(this->_root / "case");
    (void)this->_opener.create(this->_root / "case", spec, secret(""), nullptr);
    this->_opener.lock(entryOf(this->_root / "case"));
    tests::tools::expectCode([&]() {(void)this->_opener.unlock(entryOf(this->_root / "case"), secret("fake passphrase one"), false);}, Code::StorageNotSealed);
}

TEST_F(OpenerTest, LockOfABaseThatIsNotUnlockedHereIsANoOp) {
    this->_opener.lock(entryOf(this->_root / "nowhere"));
    this->_opener.wipe(entryOf(this->_root / "nowhere"));
}

/* ------------------------------- wipe ------------------------------- */

TEST_F(OpenerTest, WipeClosesTheBaseAtOnceAndItUnlocksAgain) {
    std::filesystem::create_directories(this->_root / "b-1");
    const xnote::install::OpenedBase created = this->_opener.create(this->_root / "b-1", sealedSpec(), secret("fake passphrase one"), nullptr);

    this->_opener.wipe(entryOf(this->_root / "b-1"));
    tests::tools::expectCode([&]() {put(*created.store, "r1");}, Code::StorageBaseClosed);
    EXPECT_EQ(this->_opener.unlock(entryOf(this->_root / "b-1"), secret("fake passphrase one"), false).status, UnlockStatus::Opened);
}

TEST_F(OpenerTest, TheOpenerEndSavesTheBasesStillUnlocked) {
    std::filesystem::create_directories(this->_root / "b-1");
    {
        xnote::core::BaseOpener opener{FAST};
        const xnote::install::OpenedBase created = opener.create(this->_root / "b-1", sealedSpec(), secret("fake passphrase one"), nullptr);

        put(*created.store, "r1");
    }
    xnote::core::BaseOpener again{FAST};
    const xnote::install::UnlockOutcome outcome = again.unlock(entryOf(this->_root / "b-1"), secret("fake passphrase one"), false);

    ASSERT_EQ(outcome.status, UnlockStatus::Opened);
    EXPECT_TRUE(outcome.opened.store->get("notes", "r1").has_value());
}
