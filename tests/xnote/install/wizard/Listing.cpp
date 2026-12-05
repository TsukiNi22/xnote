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
##  @file Listing.cpp

File Description:
##  Unit tests
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/BaseCatalog.hpp"
#include "xnote/install/FakeOpener.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <string>
#include <vector>

using tests::install::expectCode;
using tests::install::secret;
using utils::exception::ExternalCode;
using xnote::install::BaseCatalog;
using xnote::install::ListingChange;

namespace {

class ListingTest: public ::testing::Test {
    protected:
        tests::install::TempDir _root;
        tests::install::FakeOpener _opener;
        std::unique_ptr<BaseCatalog> _catalog;

        void SetUp(void) override
        {
            tests::install::FakeOpener::Fake& fake = this->_opener.add(this->_root, "b-aaaaaaaaaaaa", "vault", 3, "Otter", "fake passphrase one");

            fake.entry.maxFailures = 5;
            this->_opener.add(this->_root, "b-bbbbbbbbbbbb", "vault", 3, "Heron", "fake passphrase two").entry.maxFailures = 0;
            this->_opener.add(this->_root, "notes", "notebook", 0, "Notes");
            this->start(false);
        }

        void start(const bool mainRole)
        {
            this->_catalog = std::make_unique<BaseCatalog>(this->_opener, std::vector<std::filesystem::path>{this->_root.path()}, mainRole);
        }

        void unlock(const std::string& id = "b-aaaaaaaaaaaa", const std::string& passphrase = "fake passphrase one", const bool readOnly = false)
        {
            (void)this->_catalog->list();
            (void)this->_catalog->unlock(id, secret(passphrase), readOnly);
        }
};

ListingChange change(void) {return {};}

} // namespace

/* ------------------------------- settings ------------------------------- */

TEST_F(ListingTest, TheFailureLimitIsReadFromTheClearPartOfALockedBase) {
    EXPECT_EQ(this->_catalog->find("b-aaaaaaaaaaaa").maxFailures, 5);
    EXPECT_EQ(this->_catalog->find("b-bbbbbbbbbbbb").maxFailures, 0);
}

TEST_F(ListingTest, RenameAnUnlockedBase) {
    this->unlock();
    ListingChange one = change();

    one.alias = "Badger";
    const xnote::install::BaseEntry entry = this->_catalog->setListing("b-aaaaaaaaaaaa", one);

    EXPECT_EQ(entry.alias, "Badger");
    EXPECT_EQ(entry.maxFailures, 5); // unchanged
    EXPECT_EQ(this->_opener.listings.load(), 1);
    EXPECT_EQ(this->_catalog->find("b-aaaaaaaaaaaa").alias, "Badger");
    EXPECT_EQ(this->_opener.bases.at(this->_root.sub("b-aaaaaaaaaaaa")).entry.alias, "Badger");
}

TEST_F(ListingTest, TheNewListingSurvivesALockAndAScan) {
    this->unlock();
    ListingChange one = change();

    one.alias = "Badger";
    one.maxFailures = 9;
    (void)this->_catalog->setListing("b-aaaaaaaaaaaa", one);
    (void)this->_catalog->lock("b-aaaaaaaaaaaa");
    const xnote::install::BaseEntry entry = this->_catalog->find("b-aaaaaaaaaaaa");

    EXPECT_EQ(entry.alias, "Badger");
    EXPECT_EQ(entry.maxFailures, 9);
    EXPECT_TRUE(entry.locked);
}

TEST_F(ListingTest, ADisplayNameNeedsTheAcknowledgementAndCanBeRemoved) {
    this->unlock();
    ListingChange one = change();

    one.displayName = "Work";
    expectCode([&]() {(void)this->_catalog->setListing("b-aaaaaaaaaaaa", one);}, ExternalCode::InstallInvalidAlias);
    one.displayNameAck = true;
    EXPECT_EQ(this->_catalog->setListing("b-aaaaaaaaaaaa", one).displayName, "Work");
    ListingChange none = change();

    none.displayName = "";
    EXPECT_EQ(this->_catalog->setListing("b-aaaaaaaaaaaa", none).displayName, "");
    EXPECT_EQ(this->_catalog->setListing("b-aaaaaaaaaaaa", none).alias, "Otter");
}

TEST_F(ListingTest, TheFailureLimitIsZeroToFifty) {
    this->unlock();
    ListingChange one = change();

    one.maxFailures = 0;
    EXPECT_EQ(this->_catalog->setListing("b-aaaaaaaaaaaa", one).maxFailures, 0);
    one.maxFailures = 50;
    EXPECT_EQ(this->_catalog->setListing("b-aaaaaaaaaaaa", one).maxFailures, 50);
    one.maxFailures = 51;
    expectCode([&]() {(void)this->_catalog->setListing("b-aaaaaaaaaaaa", one);}, ExternalCode::StorageInvalidSpec);
    one.maxFailures = -1;
    expectCode([&]() {(void)this->_catalog->setListing("b-aaaaaaaaaaaa", one);}, ExternalCode::StorageInvalidSpec);
}

TEST_F(ListingTest, AnAliasMustBeValidAndFree) {
    this->unlock();
    ListingChange one = change();

    one.alias = "bad/alias";
    expectCode([&]() {(void)this->_catalog->setListing("b-aaaaaaaaaaaa", one);}, ExternalCode::InstallInvalidAlias);
    one.alias = "Heron"; // used by another base
    expectCode([&]() {(void)this->_catalog->setListing("b-aaaaaaaaaaaa", one);}, ExternalCode::InstallAliasTaken);
    one.alias = "Otter"; // its own
    EXPECT_NO_THROW((void)this->_catalog->setListing("b-aaaaaaaaaaaa", one));
    EXPECT_EQ(this->_opener.listings.load(), 1);
}

TEST_F(ListingTest, ALockedBaseCannotBeChanged) {
    ListingChange one = change();

    one.alias = "Badger";
    expectCode([&]() {(void)this->_catalog->setListing("b-aaaaaaaaaaaa", one);}, ExternalCode::ApiBaseLocked);
    EXPECT_EQ(this->_opener.listings.load(), 0);
}

TEST_F(ListingTest, AReadOnlyOpenCannotBeChanged) {
    this->unlock("b-aaaaaaaaaaaa", "fake passphrase one", true);
    ListingChange one = change();

    one.alias = "Badger";
    expectCode([&]() {(void)this->_catalog->setListing("b-aaaaaaaaaaaa", one);}, ExternalCode::StorageReadOnly);
}

TEST_F(ListingTest, AnOpenBaseHasNoSuchSettings) {
    (void)this->_catalog->list();
    (void)this->_catalog->open("notes", false);
    ListingChange one = change();

    one.alias = "Badger";
    expectCode([&]() {(void)this->_catalog->setListing("notes", one);}, ExternalCode::InstallNotSealed);
}

TEST_F(ListingTest, TheMainAppRoleNeverChangesTheSettings) {
    this->start(true);
    ListingChange one = change();

    one.alias = "Badger";
    expectCode([&]() {(void)this->_catalog->setListing("b-aaaaaaaaaaaa", one);}, ExternalCode::InstallSettingsLocked);
}

TEST_F(ListingTest, AnUnknownBaseIsNotFound) {
    ListingChange one = change();

    one.alias = "Badger";
    expectCode([&]() {(void)this->_catalog->setListing("nope", one);}, ExternalCode::ApiBaseNotFound);
}

/* ------------------------------- scan ------------------------------- */

TEST_F(ListingTest, ScanFindsTheBasesOfAPlaceAndTheFoldersAreKnownAfterwards) {
    this->_opener.add(this->_root, "elsewhere/trip", "notebook", 0, "Trip");
    this->_opener.add(this->_root, "elsewhere/b-cccccccccccc", "vault", 3, "Fox", "fake passphrase three");
    const std::vector<xnote::install::BaseEntry> found = this->_catalog->scan({this->_root.sub("elsewhere")});

    ASSERT_EQ(found.size(), 2u);
    EXPECT_EQ(found[0].alias, "Fox"); // sorted by alias
    EXPECT_EQ(found[1].alias, "Trip");
    EXPECT_FALSE(found[0].id.empty());
    EXPECT_EQ(found[1].folder, this->_root.sub("elsewhere/trip"));
    EXPECT_EQ(this->_catalog->idOf(this->_root.sub("elsewhere/trip")), found[1].id);
    EXPECT_NO_THROW((void)this->_catalog->open(found[1].id, false)); // joined the catalog: it opens
}

TEST_F(ListingTest, ScanTakesAPlaceThatIsItselfABase) {
    const std::vector<xnote::install::BaseEntry> found = this->_catalog->scan({this->_root.sub("notes")});

    ASSERT_EQ(found.size(), 1u);
    EXPECT_EQ(found[0].alias, "Notes");
}

TEST_F(ListingTest, TheMainAppRoleFindsEncryptedBasesAndRefusesThem) {
    this->start(true);
    this->_opener.add(this->_root, "elsewhere/trip", "notebook", 0, "Trip");
    this->_opener.add(this->_root, "elsewhere/b-cccccccccccc", "vault", 3, "Fox", "fake passphrase three");
    const std::vector<xnote::install::BaseEntry> found = this->_catalog->scan({this->_root.sub("elsewhere")});

    ASSERT_EQ(found.size(), 2u);
    EXPECT_TRUE(found[0].refused);
    EXPECT_TRUE(found[0].locked);
    EXPECT_FALSE(found[1].refused);
    expectCode([&]() {(void)this->_catalog->unlock(found[0].id, secret("fake passphrase three"), false);}, ExternalCode::InstallLevelRefused);
    EXPECT_EQ(this->_opener.unlocks.load(), 0); // never decrypted
}

TEST_F(ListingTest, ScanIgnoresMissingPlacesAndRepeatsGiveTheSameIds) {
    this->_opener.add(this->_root, "elsewhere/trip", "notebook", 0, "Trip");
    const std::vector<xnote::install::BaseEntry> first = this->_catalog->scan({this->_root.sub("missing"), this->_root.sub("elsewhere"), this->_root.sub("elsewhere")});
    const std::vector<xnote::install::BaseEntry> second = this->_catalog->scan({this->_root.sub("elsewhere")});

    ASSERT_EQ(first.size(), 1u);
    ASSERT_EQ(second.size(), 1u);
    EXPECT_EQ(first[0].id, second[0].id);
    EXPECT_TRUE(this->_catalog->scan({}).empty());
}

TEST_F(ListingTest, ScanNeverUnlocksOrOpens) {
    this->_opener.add(this->_root, "elsewhere/trip", "notebook", 0, "Trip");
    (void)this->_catalog->scan({this->_root.sub("elsewhere")});
    EXPECT_EQ(this->_opener.unlocks.load(), 0);
    EXPECT_EQ(this->_opener.opens.load(), 0);
}

/* ------------------------------- validate ------------------------------- */

TEST(ValidateTest, WithoutSecretsOnlyTheShapeIsChecked) {
    xnote::install::CreateRequest request;

    request.mode = "vault";
    request.preset = "restricted";
    request.name = "Accounts";
    EXPECT_EQ(BaseCatalog::validate(request, nullptr, nullptr, false), 3);
    expectCode([&]() {(void)BaseCatalog::validate(request, nullptr, nullptr, true);}, ExternalCode::InstallInvalidPassphrase);
    request.name.clear();
    expectCode([&]() {(void)BaseCatalog::validate(request, nullptr, nullptr, false);}, ExternalCode::ApiBadRequest);
}
