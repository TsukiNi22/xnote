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
##  @file BaseCatalog.cpp

File Description:
##  Unit tests of the base catalog: listing, roles, creation, unlock, lock, wipe (fake opener, temporary folders)
\**************************************************************/

#include "xnote/install/BaseCatalog.hpp"
#include "xnote/install/FakeOpener.hpp"
#include <condition_variable>
#include <gtest/gtest.h>
#include <algorithm>
#include <thread>
#include <string>
#include <vector>
#include <mutex>

using tests::install::expectCode;
using tests::install::secret;
using utils::exception::ExternalCode;
using xnote::install::BaseCatalog;
using xnote::install::CreateRequest;
using xnote::install::UnlockStatus;

namespace {

CreateRequest sealed(const std::string& mode = "vault")
{
    CreateRequest request;

    request.mode = mode;
    request.preset = "restricted";
    request.name = "Accounts";
    request.owner = "me";
    request.hasPassphrase = true;
    return request;
}

CreateRequest open(const std::string& name = "Notes")
{
    CreateRequest request;

    request.mode = "notebook";
    request.preset = "open";
    request.name = name;
    return request;
}

// the same dice every time: the first free word
// the first free word, a different hex digit each time (the ids of the sealed bases differ)
xnote::install::Dice wordDice(void)
{
    return [](const std::uint64_t bound) {
        static std::uint64_t counter = 0;

        return bound == 16 ? (counter++ % 16) : std::uint64_t{0};
    };
}

xnote::install::Dice firstDice(void)
{
    return [](const std::uint64_t bound) {
        (void)bound;
        return std::uint64_t{0};
    };
}

class CatalogTest: public ::testing::Test {
    protected:
        tests::install::TempDir _root;
        tests::install::FakeOpener _opener;
        xnote::crypto::SecureBuffer _pass = secret("fake passphrase one");

        void SetUp(void) override
        {
            this->_opener.add(this->_root, "notes", "notebook", 0, "Notes");
            this->_opener.add(this->_root, "b-aaaaaaaaaaaa", "vault", 3, "Otter", "fake passphrase one");
        }
};

} // namespace

/* ------------------------------- list, find ------------------------------- */

TEST_F(CatalogTest, ListSortedByAliasWithClearFieldsOnly) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    const std::vector<xnote::install::BaseEntry> entries = catalog.list();

    ASSERT_EQ(entries.size(), 2U);
    EXPECT_EQ(entries[0].alias, "Notes");
    EXPECT_EQ(entries[0].id, "notes");
    EXPECT_FALSE(entries[0].locked);
    EXPECT_EQ(entries[0].name, "Notes (real)");
    EXPECT_EQ(entries[1].alias, "Otter");
    EXPECT_EQ(entries[1].id, "b-aaaaaaaaaaaa");
    EXPECT_TRUE(entries[1].locked);
    EXPECT_TRUE(entries[1].name.empty());
    EXPECT_FALSE(entries[1].refused);
}

TEST_F(CatalogTest, TheListingNameIsTheDisplayNameWhenThereIsOne) {
    this->_opener.add(this->_root, "b-bbbbbbbbbbbb", "vault", 3, "Zebra", "fake").entry.displayName = "Aardvark photos";
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    const std::vector<xnote::install::BaseEntry> entries = catalog.list();

    ASSERT_EQ(entries.size(), 3U);
    EXPECT_EQ(entries[0].displayName, "Aardvark photos");
    EXPECT_EQ(entries[0].alias, "Zebra");
}

TEST_F(CatalogTest, IdsStayTheSameBetweenListings) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    const std::vector<xnote::install::BaseEntry> before = catalog.list();

    this->_opener.add(this->_root, "aaa-new", "notebook", 0, "New");
    const std::vector<xnote::install::BaseEntry> after = catalog.list();

    ASSERT_EQ(after.size(), 3U);
    for (const xnote::install::BaseEntry& entry: before) {
        const std::vector<xnote::install::BaseEntry>::const_iterator it = std::find_if(after.begin(), after.end(), [&](const xnote::install::BaseEntry& other) {return other.folder == entry.folder;});

        ASSERT_NE(it, after.end());
        EXPECT_EQ(it->id, entry.id);
    }
}

TEST_F(CatalogTest, FoldersWithTheSameSlugGetNumberedIds) {
    this->_opener.add(this->_root, "My Notes", "notebook", 0, "One");
    this->_opener.add(this->_root, "my-notes", "notebook", 0, "Two");
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    std::vector<std::string> ids;

    for (const xnote::install::BaseEntry& entry: catalog.list())
        ids.push_back(entry.id);
    std::sort(ids.begin(), ids.end());
    EXPECT_EQ(ids, (std::vector<std::string>{"b-aaaaaaaaaaaa", "my-notes", "my-notes-2", "notes"}));
}

TEST_F(CatalogTest, FindAndUnknown) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    EXPECT_EQ(catalog.find("notes").alias, "Notes");
    expectCode([&] {(void)catalog.find("nothing");}, ExternalCode::ApiBaseNotFound);
}

TEST_F(CatalogTest, FindSeesABaseAddedSinceTheLastListing) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    (void)catalog.list();
    this->_opener.add(this->_root, "late", "notebook", 0, "Late");
    EXPECT_EQ(catalog.find("late").alias, "Late");
}

/* ------------------------------- main app role ------------------------------- */

TEST_F(CatalogTest, MainRoleListsEveryBaseButRefusesTheNonOpenOnes) {
    this->_opener.add(this->_root, "sens", "profiler", 2, "Sensitive");
    BaseCatalog catalog(this->_opener, {this->_root.path()}, true);
    const std::vector<xnote::install::BaseEntry> entries = catalog.list();

    ASSERT_EQ(entries.size(), 3U);
    for (const xnote::install::BaseEntry& entry: entries) {
        if (entry.id == "notes") {
            EXPECT_FALSE(entry.refused);
            EXPECT_FALSE(entry.locked);
        } else {
            EXPECT_TRUE(entry.refused) << entry.id;
            EXPECT_TRUE(entry.locked) << entry.id;
        }
    }
}

TEST_F(CatalogTest, MainRoleRefusesToUnlockBeforeReadingTheOpener) {
    BaseCatalog catalog(this->_opener, {this->_root.path()}, true);

    expectCode([&] {(void)catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false);}, ExternalCode::InstallLevelRefused);
    expectCode([&] {catalog.checkUnlock(catalog.find("b-aaaaaaaaaaaa"));}, ExternalCode::InstallLevelRefused);
    EXPECT_EQ(this->_opener.unlocks, 0);
}

TEST_F(CatalogTest, MainRoleCreatesOpenBasesOnly) {
    BaseCatalog catalog(this->_opener, {this->_root.path()}, true);

    expectCode([&] {(void)catalog.create(sealed("profiler"), &this->_pass, nullptr);}, ExternalCode::InstallLevelRefused);
    EXPECT_EQ(catalog.create(open("Plain"), nullptr, nullptr).entry.id, "plain");
}

/* ------------------------------- unlock ------------------------------- */

TEST_F(CatalogTest, UnlockOpensTheBaseAndShowsItsRealFields) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    const xnote::install::UnlockOutcome outcome = catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false);

    EXPECT_EQ(outcome.status, UnlockStatus::Opened);
    EXPECT_NE(outcome.opened.store, nullptr);
    EXPECT_EQ(outcome.opened.entry.id, "b-aaaaaaaaaaaa");
    EXPECT_EQ(outcome.opened.entry.name, "Otter (real)");
    EXPECT_FALSE(outcome.opened.entry.locked);
    EXPECT_FALSE(outcome.opened.entry.readOnly);
    EXPECT_TRUE(catalog.isUnlocked("b-aaaaaaaaaaaa"));
    const xnote::install::BaseEntry after = catalog.find("b-aaaaaaaaaaaa");

    EXPECT_FALSE(after.locked);
    EXPECT_EQ(after.owner, "owner.example");
}

TEST_F(CatalogTest, UnlockReadOnly) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    const xnote::install::UnlockOutcome outcome = catalog.unlock("b-aaaaaaaaaaaa", this->_pass, true);

    EXPECT_TRUE(outcome.opened.entry.readOnly);
    EXPECT_TRUE(catalog.find("b-aaaaaaaaaaaa").readOnly);
}

TEST_F(CatalogTest, WrongPassphraseIsAnOutcomeWithTheFailuresLeft) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    const xnote::crypto::SecureBuffer wrong = secret("fake wrong passphrase");
    xnote::install::UnlockOutcome outcome = catalog.unlock("b-aaaaaaaaaaaa", wrong, false);

    EXPECT_EQ(outcome.status, UnlockStatus::WrongPassphrase);
    ASSERT_TRUE(outcome.remaining.has_value());
    EXPECT_EQ(*outcome.remaining, 4);
    EXPECT_FALSE(catalog.isUnlocked("b-aaaaaaaaaaaa"));
    outcome = catalog.unlock("b-aaaaaaaaaaaa", wrong, false);
    EXPECT_EQ(*outcome.remaining, 3);
    EXPECT_EQ(catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false).status, UnlockStatus::Opened); // the counter is the opener's
}

TEST_F(CatalogTest, WrongPassphraseWithoutSelfDestructHasNoCounter) {
    this->_opener.bases.at(this->_root.sub("b-aaaaaaaaaaaa")).maxFailures = 0;
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    const xnote::install::UnlockOutcome outcome = catalog.unlock("b-aaaaaaaaaaaa", secret("fake wrong passphrase"), false);

    EXPECT_EQ(outcome.status, UnlockStatus::WrongPassphrase);
    EXPECT_FALSE(outcome.remaining.has_value());
}

TEST_F(CatalogTest, SelfDestructRemovesTheBaseAndEveryLaterCallIsDestroyed) {
    this->_opener.bases.at(this->_root.sub("b-aaaaaaaaaaaa")).maxFailures = 2;
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    const xnote::crypto::SecureBuffer wrong = secret("fake wrong passphrase");

    EXPECT_EQ(catalog.unlock("b-aaaaaaaaaaaa", wrong, false).status, UnlockStatus::WrongPassphrase);
    EXPECT_EQ(catalog.unlock("b-aaaaaaaaaaaa", wrong, false).status, UnlockStatus::Destroyed);
    expectCode([&] {(void)catalog.find("b-aaaaaaaaaaaa");}, ExternalCode::InstallBaseDestroyed);
    expectCode([&] {(void)catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false);}, ExternalCode::InstallBaseDestroyed);
    EXPECT_EQ(catalog.list().size(), 1U);
}

TEST_F(CatalogTest, UnlockOfAnOpenBaseIsNotSealed) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    expectCode([&] {(void)catalog.unlock("notes", this->_pass, false);}, ExternalCode::InstallNotSealed);
    EXPECT_EQ(this->_opener.unlocks, 0);
}

TEST_F(CatalogTest, UnlockTwiceIsRefused) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    (void)catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false);
    expectCode([&] {(void)catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false);}, ExternalCode::InstallAlreadyUnlocked);
}

TEST_F(CatalogTest, UnlockUnknownBase) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    expectCode([&] {(void)catalog.unlock("nothing", this->_pass, false);}, ExternalCode::ApiBaseNotFound);
}

TEST_F(CatalogTest, ASecondUnlockWhileOneRunsIsBusy) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    std::mutex gate;
    std::condition_variable condition;
    bool inside = false;
    bool release = false;

    this->_opener.unlockHook = [&] {
        std::unique_lock<std::mutex> lock(gate);

        inside = true;
        condition.notify_all();
        condition.wait_for(lock, std::chrono::seconds(10), [&] {return release;});
    };
    std::thread first([&] {(void)catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false);});

    {
        std::unique_lock<std::mutex> lock(gate);

        ASSERT_TRUE(condition.wait_for(lock, std::chrono::seconds(10), [&] {return inside;}));
    }
    expectCode([&] {(void)catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false);}, ExternalCode::InstallUnlockBusy);
    {
        std::lock_guard<std::mutex> lock(gate);

        release = true;
    }
    condition.notify_all();
    first.join();
    EXPECT_TRUE(catalog.isUnlocked("b-aaaaaaaaaaaa"));
}

TEST_F(CatalogTest, AnOpenerExceptionFreesTheBusyFlag) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    this->_opener.unlockHook = [] {throw utils::exception::ErrorException(ExternalCode::StorageIo);};
    expectCode([&] {(void)catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false);}, ExternalCode::StorageIo);
    this->_opener.unlockHook = nullptr;
    EXPECT_EQ(catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false).status, UnlockStatus::Opened);
}

/* ------------------------------- lock ------------------------------- */

TEST_F(CatalogTest, LockClosesTheBaseAndShowsItLocked) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    (void)catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false);
    const xnote::install::BaseEntry entry = catalog.lock("b-aaaaaaaaaaaa");

    EXPECT_TRUE(entry.locked);
    EXPECT_TRUE(entry.name.empty());
    EXPECT_FALSE(catalog.isUnlocked("b-aaaaaaaaaaaa"));
    EXPECT_EQ(this->_opener.locks, 1);
    EXPECT_EQ(catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false).status, UnlockStatus::Opened); // and again
}

TEST_F(CatalogTest, LockOfALockedBaseIsIdempotent) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    EXPECT_TRUE(catalog.lock("b-aaaaaaaaaaaa").locked);
    EXPECT_EQ(this->_opener.locks, 0);
}

TEST_F(CatalogTest, LockOfAnOpenBaseIsNotSealed) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    expectCode([&] {(void)catalog.lock("notes");}, ExternalCode::InstallNotSealed);
}

TEST_F(CatalogTest, ALastSaveThatFailsStillLocks) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    (void)catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false);
    this->_opener.failLock = true;
    expectCode([&] {(void)catalog.lock("b-aaaaaaaaaaaa");}, ExternalCode::StorageIo);
    EXPECT_FALSE(catalog.isUnlocked("b-aaaaaaaaaaaa"));
    EXPECT_TRUE(catalog.find("b-aaaaaaaaaaaa").locked);
}

TEST_F(CatalogTest, WipeAllClosesTheSealedAndSensitiveBasesWithoutSaving) {
    this->_opener.add(this->_root, "b-cccccccccccc", "profiler", 1, "Heron", "fake passphrase one");
    this->_opener.add(this->_root, "sens", "profiler", 2, "Sensitive");
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    (void)catalog.unlock("b-aaaaaaaaaaaa", this->_pass, false);
    (void)catalog.unlock("b-cccccccccccc", this->_pass, false);
    catalog.wipeAll();
    EXPECT_EQ(this->_opener.wipes, 2);
    EXPECT_EQ(this->_opener.locks, 0);
    EXPECT_FALSE(catalog.isUnlocked("b-aaaaaaaaaaaa"));
    EXPECT_FALSE(catalog.isUnlocked("b-cccccccccccc"));
}

TEST_F(CatalogTest, WipeAllWithNothingOpenDoesNothing) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    catalog.wipeAll();
    EXPECT_EQ(this->_opener.wipes, 0);
}

/* ------------------------------- create ------------------------------- */

TEST_F(CatalogTest, CreateAnOpenBase) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    const xnote::install::OpenedBase opened = catalog.create(open("My Trip"), nullptr, nullptr);

    EXPECT_NE(opened.store, nullptr);
    EXPECT_EQ(opened.entry.id, "my-trip");
    EXPECT_EQ(opened.entry.alias, "My Trip");
    EXPECT_EQ(opened.entry.kind, "open");
    EXPECT_EQ(opened.entry.level, 0);
    EXPECT_FALSE(opened.entry.locked);
    EXPECT_TRUE(std::filesystem::is_directory(this->_root.sub("my-trip")));
    EXPECT_EQ(catalog.list().size(), 3U);
}

TEST_F(CatalogTest, TwoOpenBasesWithTheSameNameGetDifferentFolders) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    EXPECT_EQ(catalog.create(open("Trip"), nullptr, nullptr).entry.id, "trip");
    EXPECT_EQ(catalog.create(open("Trip"), nullptr, nullptr).entry.id, "trip-2");
}

TEST_F(CatalogTest, CreateASealedBase) {
    BaseCatalog catalog(this->_opener, {this->_root.path()}, false, firstDice());
    const xnote::crypto::SecureBuffer duress = secret("fake duress passphrase");
    CreateRequest request = sealed();

    request.hasDuress = true;
    request.duressAction = "decoy";
    request.maxFailures = 3;
    const xnote::install::OpenedBase opened = catalog.create(request, &this->_pass, &duress);

    EXPECT_EQ(opened.entry.kind, "sealed");
    EXPECT_EQ(opened.entry.level, 3);
    EXPECT_EQ(opened.entry.id.size(), 14U);
    EXPECT_EQ(opened.entry.id.substr(0, 2), "b-");
    EXPECT_EQ(opened.entry.alias, "Heron"); // "Otter" is taken by the base found in the folder: the next free word
    EXPECT_EQ(opened.entry.name, "Accounts");
    EXPECT_FALSE(opened.entry.locked);
    const tests::install::FakeOpener::Fake& fake = this->_opener.bases.at(this->_root.sub(opened.entry.id));

    EXPECT_EQ(fake.passphrase, "fake passphrase one");
    EXPECT_EQ(fake.duress, "fake duress passphrase");
    EXPECT_EQ(fake.duressAction, "decoy");
    EXPECT_EQ(fake.maxFailures, 3);
    EXPECT_TRUE(catalog.isUnlocked(opened.entry.id));
}

TEST_F(CatalogTest, ASealedBaseGetsThePickedAliasNumberedWhenTaken) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    CreateRequest request = sealed();

    request.alias = "Otter";
    EXPECT_EQ(catalog.create(request, &this->_pass, nullptr).entry.alias, "Otter (2)");
    request.alias = "Fresh name";
    EXPECT_EQ(catalog.create(request, &this->_pass, nullptr).entry.alias, "Fresh name");
}

TEST_F(CatalogTest, ASealedBaseGetsAGeneratedAliasOfTheTheme) {
    BaseCatalog catalog(this->_opener, {this->_root.path()}, false, wordDice());
    CreateRequest request = sealed();

    request.theme = "minerals";
    EXPECT_EQ(catalog.create(request, &this->_pass, nullptr).entry.alias, "Quartz");
    EXPECT_EQ(catalog.create(request, &this->_pass, nullptr).entry.alias, "Basalt");
}

TEST_F(CatalogTest, ADiceThatRepeatsTheSameIdGivesUp) {
    BaseCatalog catalog(this->_opener, {this->_root.path()}, false, firstDice());
    const CreateRequest request = sealed();

    (void)catalog.create(request, &this->_pass, nullptr);
    expectCode([&] {(void)catalog.create(request, &this->_pass, nullptr);}, ExternalCode::InstallBaseExists);
}

TEST_F(CatalogTest, TheDisplayNameNeedsTheAcknowledgement) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    CreateRequest request = sealed();

    request.displayName = "Holiday photos";
    expectCode([&] {(void)catalog.create(request, &this->_pass, nullptr);}, ExternalCode::InstallInvalidAlias);
    EXPECT_EQ(catalog.list().size(), 2U);
    request.displayNameAck = true;
    const xnote::install::OpenedBase opened = catalog.create(request, &this->_pass, nullptr);

    EXPECT_EQ(opened.entry.displayName, "Holiday photos");
    request.displayName = "line\nbreak";
    expectCode([&] {(void)catalog.create(request, &this->_pass, nullptr);}, ExternalCode::InstallInvalidAlias);
}

TEST_F(CatalogTest, InvalidAliasAndTheme) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    CreateRequest request = sealed();

    request.alias = "bad/alias";
    expectCode([&] {(void)catalog.create(request, &this->_pass, nullptr);}, ExternalCode::InstallInvalidAlias);
    request.alias.reset();
    request.theme = "colors";
    expectCode([&] {(void)catalog.create(request, &this->_pass, nullptr);}, ExternalCode::ApiBadRequest);
    request.alias = "Otter";
    request.theme = "animals";
    expectCode([&] {(void)catalog.create(request, &this->_pass, nullptr);}, ExternalCode::ApiBadRequest); // alias and theme together
}

TEST_F(CatalogTest, TheRulesOfTheLevels) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    CreateRequest request = open();

    request.preset = "restricted";
    expectCode([&] {(void)catalog.create(request, &this->_pass, nullptr);}, ExternalCode::InstallInvalidLevel);
    request = sealed();
    request.preset = "open";
    expectCode([&] {(void)catalog.create(request, nullptr, nullptr);}, ExternalCode::InstallInvalidLevel);
    EXPECT_EQ(catalog.list().size(), 2U);
}

TEST_F(CatalogTest, ASealedBaseNeedsAPassphrase) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    CreateRequest request = sealed();
    const xnote::crypto::SecureBuffer empty;

    expectCode([&] {(void)catalog.create(request, nullptr, nullptr);}, ExternalCode::InstallInvalidPassphrase);
    expectCode([&] {(void)catalog.create(request, &empty, nullptr);}, ExternalCode::InstallInvalidPassphrase);
    request.hasPassphrase = false;
    expectCode([&] {(void)catalog.create(request, &this->_pass, nullptr);}, ExternalCode::InstallInvalidPassphrase);
}

TEST_F(CatalogTest, TheDuressPassphraseMustDiffer) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    CreateRequest request = sealed();
    const xnote::crypto::SecureBuffer same = secret("fake passphrase one");

    request.hasDuress = true;
    request.duressAction = "wipe";
    expectCode([&] {(void)catalog.create(request, &this->_pass, &same);}, ExternalCode::InstallInvalidPassphrase);
    expectCode([&] {(void)catalog.create(request, &this->_pass, nullptr);}, ExternalCode::InstallInvalidPassphrase);
}

TEST_F(CatalogTest, DuressNeedsItsActionAndTheActionItsPassphrase) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    const xnote::crypto::SecureBuffer duress = secret("fake duress passphrase");
    CreateRequest request = sealed();

    request.hasDuress = true;
    expectCode([&] {(void)catalog.create(request, &this->_pass, &duress);}, ExternalCode::ApiBadRequest);
    request.duressAction = "burn";
    expectCode([&] {(void)catalog.create(request, &this->_pass, &duress);}, ExternalCode::ApiBadRequest);
    request.hasDuress = false;
    request.duressAction = "decoy";
    expectCode([&] {(void)catalog.create(request, &this->_pass, nullptr);}, ExternalCode::ApiBadRequest);
}

TEST_F(CatalogTest, MaxFailuresRange) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    CreateRequest request = sealed();

    for (const int bad: {-1, 51, 1000}) {
        request.maxFailures = bad;
        expectCode([&] {(void)catalog.create(request, &this->_pass, nullptr);}, ExternalCode::ApiBadRequest);
    }
    for (const int good: {0, 1, 50}) {
        request.maxFailures = good;
        EXPECT_NO_THROW((void)catalog.create(request, &this->_pass, nullptr));
    }
    EXPECT_EQ(this->_opener.bases.size(), 5U);
}

TEST_F(CatalogTest, FieldsOfTheSealedBasesAreRefusedOnAnOpenBase) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    const xnote::crypto::SecureBuffer duress = secret("fake duress passphrase");

    for (int field = 0; field < 7; field++) {
        CreateRequest request = open();

        if (field == 0) request.alias = "Otter";
        if (field == 1) request.theme = "animals";
        if (field == 2) request.displayName = "Name";
        if (field == 3) request.maxFailures = 3;
        if (field == 4) request.hasPassphrase = true;
        if (field == 5) {request.hasDuress = true; request.duressAction = "wipe";}
        if (field == 6) request.duressAction = "wipe";
        expectCode([&] {(void)catalog.create(request, &this->_pass, &duress);}, ExternalCode::ApiBadRequest);
    }
}

TEST_F(CatalogTest, NameAndOwnerLimits) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    CreateRequest request = open("");

    expectCode([&] {(void)catalog.create(request, nullptr, nullptr);}, ExternalCode::ApiBadRequest);
    request.name = std::string(129, 'a');
    expectCode([&] {(void)catalog.create(request, nullptr, nullptr);}, ExternalCode::ApiBadRequest);
    request.name = "bad\nname";
    expectCode([&] {(void)catalog.create(request, nullptr, nullptr);}, ExternalCode::ApiBadRequest);
    request.name = "ok";
    request.owner = std::string(129, 'a');
    expectCode([&] {(void)catalog.create(request, nullptr, nullptr);}, ExternalCode::ApiBadRequest);
    request.owner = std::string(128, 'a');
    EXPECT_NO_THROW((void)catalog.create(request, nullptr, nullptr));
}

TEST_F(CatalogTest, AFailedCreationLeavesNoFolder) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    this->_opener.failCreate = true;
    expectCode([&] {(void)catalog.create(open("Gone"), nullptr, nullptr);}, ExternalCode::StorageIo);
    EXPECT_FALSE(std::filesystem::exists(this->_root.sub("gone")));
    EXPECT_EQ(catalog.list().size(), 2U);
    this->_opener.failCreate = false;
    EXPECT_EQ(catalog.create(open("Gone"), nullptr, nullptr).entry.id, "gone");
}

TEST_F(CatalogTest, CreateNeedsAnInstallFolder) {
    BaseCatalog catalog(this->_opener, {});

    expectCode([&] {(void)catalog.create(open(), nullptr, nullptr);}, ExternalCode::ApiBadRequest);
}

TEST_F(CatalogTest, CreateMakesTheInstallFolderWhenMissing) {
    BaseCatalog catalog(this->_opener, {this->_root.sub("fresh")});

    EXPECT_EQ(catalog.create(open("First"), nullptr, nullptr).entry.id, "first");
    EXPECT_TRUE(std::filesystem::is_directory(this->_root.sub("fresh") / "first"));
}

TEST_F(CatalogTest, TheBaseCreatedHereIsListedUnlocked) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    const xnote::install::OpenedBase opened = catalog.create(sealed(), &this->_pass, nullptr);

    for (const xnote::install::BaseEntry& entry: catalog.list()) {
        if (entry.id == opened.entry.id) {
            EXPECT_FALSE(entry.locked);
            EXPECT_EQ(entry.name, "Accounts");
        }
    }
    (void)catalog.lock(opened.entry.id);
    for (const xnote::install::BaseEntry& entry: catalog.list()) {
        if (entry.id == opened.entry.id) {
            EXPECT_TRUE(entry.locked);
            EXPECT_TRUE(entry.name.empty());
        }
    }
}

/* ------------------------------- open (an Open base from the picker) ------------------------------- */

TEST_F(CatalogTest, OpenOpensAnOpenBaseAndKeepsItOpen) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});
    const xnote::install::OpenedBase opened = catalog.open("notes", false);

    EXPECT_NE(opened.store, nullptr);
    EXPECT_EQ(opened.entry.id, "notes");
    EXPECT_EQ(opened.entry.kind, "open");
    EXPECT_FALSE(opened.entry.locked);
    EXPECT_FALSE(opened.entry.readOnly);
    EXPECT_EQ(opened.entry.name, "Notes (real)");
    EXPECT_TRUE(catalog.isUnlocked("notes"));
    EXPECT_EQ(this->_opener.opens, 1);
    expectCode([&]() {(void)catalog.open("notes", false);}, ExternalCode::InstallAlreadyUnlocked);
}

TEST_F(CatalogTest, OpenReadOnlyIsKeptInTheEntry) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    EXPECT_TRUE(catalog.open("notes", true).entry.readOnly);
    EXPECT_TRUE(catalog.find("notes").readOnly);
}

TEST_F(CatalogTest, OpenRefusesASealedBaseAndAnUnknownOne) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    expectCode([&]() {(void)catalog.open("b-aaaaaaaaaaaa", false);}, ExternalCode::InstallSealed);
    expectCode([&]() {(void)catalog.open("nothing", false);}, ExternalCode::ApiBaseNotFound);
    EXPECT_EQ(this->_opener.opens, 0);
}

TEST_F(CatalogTest, OpenIsRefusedForAnOpenBaseOfALevelTheMainRoleDoesNotOpen) {
    this->_opener.add(this->_root, "sensitive", "profiler", XNOTE_LEVEL_SENSITIVE, "Case");
    BaseCatalog catalog(this->_opener, {this->_root.path()}, true);

    expectCode([&]() {(void)catalog.open("sensitive", false);}, ExternalCode::InstallLevelRefused);
    EXPECT_TRUE(catalog.open("notes", false).store != nullptr);
}

TEST_F(CatalogTest, AFailedOpenFreesTheBaseForANewTry) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    this->_opener.failOpen = true;
    expectCode([&]() {(void)catalog.open("notes", false);}, ExternalCode::StorageBaseLocked);
    EXPECT_FALSE(catalog.isUnlocked("notes"));
    this->_opener.failOpen = false;
    EXPECT_NE(catalog.open("notes", false).store, nullptr);
}

TEST_F(CatalogTest, WipeAllWipesASensitiveOpenBaseButNotAPlainOne) {
    this->_opener.add(this->_root, "sensitive", "profiler", XNOTE_LEVEL_SENSITIVE, "Case");
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    (void)catalog.open("notes", false);
    (void)catalog.open("sensitive", false);
    catalog.wipeAll();
    EXPECT_EQ(this->_opener.wipes, 1);
    EXPECT_TRUE(catalog.isUnlocked("notes"));
    EXPECT_FALSE(catalog.isUnlocked("sensitive"));
}

/* ------------------------------- the base of the command line ------------------------------- */

TEST_F(CatalogTest, AFolderAddedByHandGetsAnIdAndUnlocksLikeTheOthers) {
    tests::install::TempDir elsewhere;

    this->_opener.add(elsewhere, "Field Case", "vault", 3, "Basalt", "fake passphrase one");
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    catalog.addFolder(elsewhere.sub("Field Case"));
    const std::string id = catalog.idOf(elsewhere.sub("Field Case"));

    EXPECT_EQ(id, "field-case");
    EXPECT_EQ(catalog.idOf(elsewhere.sub("Field Case") / ".." / "Field Case"), id); // the real path counts
    EXPECT_EQ(catalog.idOf(elsewhere.sub("nothing")), "");
    EXPECT_TRUE(catalog.find(id).locked);
    EXPECT_EQ(catalog.unlock(id, this->_pass, false).status, UnlockStatus::Opened);
}

TEST_F(CatalogTest, AnExcludedFolderIsListedNoMore) {
    BaseCatalog catalog(this->_opener, {this->_root.path()});

    catalog.exclude(this->_root.sub("notes"));
    for (const xnote::install::BaseEntry& entry: catalog.list())
        EXPECT_NE(entry.folder, this->_root.sub("notes"));
    EXPECT_EQ(catalog.idOf(this->_root.sub("notes")), "");
}
