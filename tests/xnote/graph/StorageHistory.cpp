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
##  @file StorageHistory.cpp
File Description:
##  Unit tests of storage::History: edges, one revision, the trash, purge by date and by count, compaction
\**************************************************************/
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/storage/TempBase.hpp"
#include "xnote/storage/History.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/storage/Sql.hpp"
#include <gtest/gtest.h>
#include <optional>
#include <fstream>
#include <string>
#include <vector>

using Code = utils::exception::ExternalCode;
using xnote::storage::Op;

/* ------------------------------- fixture ------------------------------- */

namespace {

class HistoryTest: public ::testing::Test {
    protected:
        tests::storage::TempBase _temp;
        xnote::storage::Base _base;
        xnote::storage::Repository _repository;
        xnote::storage::History _history;
        xnote::storage::Author _me = {"Ada example", false};

        HistoryTest(): _base(this->_temp.getFolder()), _repository(this->_base), _history(this->_base) {this->_base.open();};

        // a record with `count` revisions in all (the creation and count - 1 updates)
        void fill(const std::string& kind, const std::string& id, const int count)
        {
            xnote::storage::Record record = this->_repository.create(kind, R"({"n":0})", this->_me, id);

            for (int i = 1; i < count; ++i)
                record = this->_repository.update(kind, id, "{\"n\":" + std::to_string(i) + "}", record.rev, this->_me);
        }
};

}

/* ------------------------------- reads ------------------------------- */

TEST_F(HistoryTest, EdgesAreListed) {
    this->fill("pages", "a", 1);
    this->_repository.setEdges({"pages", "a"}, "link", {{"pages", "b"}, {"pages", "c"}});

    const std::vector<xnote::storage::Edge> edges = this->_history.listEdges();

    ASSERT_EQ(edges.size(), 2u);
    EXPECT_EQ(edges[0].from.id, "a");
    EXPECT_EQ(edges[0].kind, "link");
    EXPECT_EQ(edges[0].to.id, "b");
}

TEST_F(HistoryTest, OneRevisionIsReadWithItsSnapshot) {
    this->fill("pages", "a", 3);
    const std::optional<xnote::storage::Revision> second = this->_history.getRevision("pages", "a", 2);

    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->data, R"({"n":1})");
    EXPECT_EQ(second->op, Op::Update);
    EXPECT_EQ(second->author.name, "Ada example");
    EXPECT_FALSE(this->_history.getRevision("pages", "a", 9).has_value());
    tests::storage::expectCode([&] {(void)this->_history.getRevision("pages", "nope", 1);}, Code::StorageNotFound);
}

TEST_F(HistoryTest, TheTrashListsDeletedRecordsNewestFirst) {
    this->fill("pages", "a", 1);
    this->fill("pages", "b", 1);
    this->fill("tasks", "t", 1);
    (void)this->_repository.remove("pages", "a", 1, this->_me);
    (void)this->_repository.remove("tasks", "t", 1, {"Bot example", true});
    const std::vector<xnote::storage::Trashed> all = this->_history.listDeleted("");

    ASSERT_EQ(all.size(), 2u);
    EXPECT_EQ(all[0].id, "t"); // the last one deleted
    EXPECT_TRUE(all[0].author.ai);
    EXPECT_EQ(all[0].rev, 2u);
    EXPECT_EQ(all[1].data, R"({"n":0})");
    ASSERT_EQ(this->_history.listDeleted("pages").size(), 1u);
    EXPECT_EQ(this->_history.listDeleted("pages")[0].id, "a");
}

/* ------------------------------- purge ------------------------------- */

TEST_F(HistoryTest, PurgeByCountKeepsTheNewestRevisionsOfEachRecord) {
    xnote::storage::PurgeSpec spec;

    this->fill("pages", "a", 10);
    this->fill("pages", "b", 2);
    spec.keep = 3;
    EXPECT_EQ(this->_history.purgePlan(spec).revisions, 7u);
    EXPECT_EQ(this->_history.purgeRevisions(spec, 5), 5u); // a batch
    EXPECT_EQ(this->_history.purgeRevisions(spec, 5), 2u);
    EXPECT_EQ(this->_history.purgeRevisions(spec, 5), 0u);
    const std::vector<xnote::storage::Revision> kept = this->_repository.history("pages", "a");

    ASSERT_EQ(kept.size(), 3u);
    EXPECT_EQ(kept.front().rev, 8u);
    EXPECT_EQ(kept.back().rev, 10u);
    EXPECT_EQ(this->_repository.history("pages", "b").size(), 2u);
    EXPECT_EQ(this->_repository.get("pages", "a")->rev, 10u); // the records are untouched
}

TEST_F(HistoryTest, PurgeByDateKeepsTheLatestRevisionWhateverItsAge) {
    xnote::storage::PurgeSpec spec;

    this->fill("pages", "a", 4);
    spec.before = xnote::storage::sql::now() + 60000; // everything is older
    EXPECT_EQ(this->_history.purgeRevisions(spec, 100), 3u);
    ASSERT_EQ(this->_repository.history("pages", "a").size(), 1u);
    EXPECT_EQ(this->_repository.history("pages", "a")[0].rev, 4u);
    spec.before = 1; // nothing is that old
    EXPECT_EQ(this->_history.purgePlan(spec).revisions, 0u);
}

TEST_F(HistoryTest, ADeletedRecordKeepsItsLastRevisionToBeRestored) {
    xnote::storage::PurgeSpec spec;

    this->fill("pages", "a", 5);
    (void)this->_repository.remove("pages", "a", 5, this->_me); // rev 6 is the deletion
    spec.keep = 1;
    EXPECT_EQ(this->_history.purgeRevisions(spec, 100), 4u);
    const std::vector<xnote::storage::Revision> kept = this->_repository.history("pages", "a");

    ASSERT_EQ(kept.size(), 2u);
    EXPECT_EQ(kept[0].rev, 5u); // the last data
    EXPECT_EQ(kept[1].op, Op::Delete);
    EXPECT_EQ(this->_repository.revert("pages", "a", 5, this->_me).data, R"({"n":4})");
}

TEST_F(HistoryTest, PurgeCanBeLimitedToSomeKinds) {
    xnote::storage::PurgeSpec spec;

    this->fill("pages", "a", 5);
    this->fill("tasks", "t", 5);
    spec.keep = 1;
    spec.kinds = {"tasks"};
    EXPECT_EQ(this->_history.purgeRevisions(spec, 100), 4u);
    EXPECT_EQ(this->_repository.history("pages", "a").size(), 5u);
    EXPECT_EQ(this->_repository.history("tasks", "t").size(), 1u);
}

TEST_F(HistoryTest, ErasingTheTrashRemovesRowsRevisionsAndOutgoingEdges) {
    xnote::storage::PurgeSpec spec;

    this->fill("pages", "gone", 3);
    this->fill("pages", "live", 3);
    this->_repository.setEdges({"pages", "gone"}, "link", {{"pages", "live"}});
    this->_repository.setEdges({"pages", "live"}, "link", {{"pages", "gone"}});
    (void)this->_repository.remove("pages", "gone", 3, this->_me);
    spec.keep = 1;
    spec.trash = true;
    EXPECT_EQ(this->_history.purgePlan(spec).records, 1u);
    EXPECT_EQ(this->_history.purgeTrash(spec, 10), 1u);
    EXPECT_EQ(this->_history.purgeTrash(spec, 10), 0u);
    EXPECT_FALSE(this->_repository.get("pages", "gone").has_value());
    EXPECT_TRUE(this->_repository.get("pages", "live").has_value());
    EXPECT_TRUE(this->_repository.getEdges({"pages", "gone"}).empty());
    EXPECT_EQ(this->_repository.getEdges({"pages", "live"}).size(), 1u); // the edge to it stays: a missing target now
    EXPECT_TRUE(this->_history.listDeleted("").empty());
}

TEST(HistoryReadOnly, AReadOnlyBaseRefusesEveryPurgeStep) {
    tests::storage::TempBase temp;
    xnote::storage::Base base(temp.getFolder());
    xnote::storage::PurgeSpec spec;

    base.open(true);
    const xnote::storage::History history(base);

    spec.keep = 1;
    EXPECT_EQ(history.purgePlan(spec).revisions, 0u); // the plan only reads
    xnote::storage::History writer(base);

    tests::storage::expectCode([&] {(void)writer.purgeRevisions(spec, 10);}, Code::StorageReadOnly);
    tests::storage::expectCode([&] {(void)writer.purgeTrash(spec, 10);}, Code::StorageReadOnly);
    tests::storage::expectCode([&] {writer.compact();}, Code::StorageReadOnly);
    tests::storage::expectCode([&] {(void)writer.removeBackup();}, Code::StorageReadOnly);
}

/* ------------------------------- compact ------------------------------- */

TEST_F(HistoryTest, CompactShrinksTheFileAfterAPurge) {
    xnote::storage::PurgeSpec spec;
    const std::string big(60000, 'x');
    xnote::storage::Record record = this->_repository.create("pages", "{\"b\":\"" + big + "\"}", this->_me, "a");

    for (int i = 0; i < 40; ++i)
        record = this->_repository.update("pages", "a", "{\"b\":\"" + big + std::to_string(i) + "\"}", record.rev, this->_me);
    const std::uint64_t before = this->_history.fileSize();

    spec.keep = 1;
    EXPECT_EQ(this->_history.purgeRevisions(spec, 1000), 40u);
    this->_history.compact();
    EXPECT_LT(this->_history.fileSize(), before / 4);
    EXPECT_EQ(this->_repository.history("pages", "a").size(), 1u);
}

TEST_F(HistoryTest, TheBackupIsRemovedOnRequest) {
    EXPECT_FALSE(this->_history.hasBackup());
    EXPECT_FALSE(this->_history.removeBackup());
    std::ofstream(this->_temp.getFolder() / "base.prev") << "old";
    EXPECT_TRUE(this->_history.hasBackup());
    EXPECT_TRUE(this->_history.removeBackup());
    EXPECT_FALSE(this->_history.hasBackup());
}
