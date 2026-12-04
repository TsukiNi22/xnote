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
##  @file Repository.cpp

File Description:
##  Unit tests of the records: create, read, list, update, delete, history, revert, purge, edges, changes
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/storage/TempBase.hpp"
#include "xnote/storage/Base.hpp"
#include <gtest/gtest.h>
#include <optional>
#include <cstdint>
#include <string>
#include <vector>

using utils::exception::ExternalCode;

/* ------------------------------- fixture ------------------------------- */

namespace {

class RepositoryTest: public ::testing::Test {
    protected:
        tests::storage::TempBase _temp;
        xnote::storage::Base _base{this->_temp.getFolder()};
        xnote::storage::Repository _repository{this->_base};
        xnote::storage::Author _author{"Ada example", false};

        void SetUp(void) override {this->_base.open();};

        xnote::storage::Record page(const std::string& id, const std::string& title) {return this->_repository.create("pages", "{\"title\":\"" + title + "\"}", this->_author, id);};
};

}

/* ------------------------------- create / get ------------------------------- */

TEST_F(RepositoryTest, CreateWithAnId) {
    const xnote::storage::Record record = this->page("welcome", "Welcome");
    const std::optional<xnote::storage::Record> read = this->_repository.get("pages", "welcome");

    EXPECT_EQ(record.kind, "pages");
    EXPECT_EQ(record.id, "welcome");
    EXPECT_EQ(record.rev, 1u);
    EXPECT_GT(record.created, 0);
    EXPECT_EQ(record.created, record.updated);
    EXPECT_FALSE(record.deleted);
    ASSERT_TRUE(read.has_value());
    EXPECT_EQ(read->data, "{\"title\":\"Welcome\"}");
    EXPECT_EQ(read->rev, 1u);
    EXPECT_EQ(read->created, record.created);
}

TEST_F(RepositoryTest, CreateMakesAUlid) {
    const xnote::storage::Record first = this->_repository.create("pages", "{}", this->_author);
    const xnote::storage::Record second = this->_repository.create("pages", "{}", this->_author);

    EXPECT_EQ(first.id.size(), 26u);
    EXPECT_NE(first.id, second.id);
    EXPECT_EQ(first.id.find_first_not_of("0123456789ABCDEFGHJKMNPQRSTVWXYZ"), std::string::npos);
    EXPECT_TRUE(this->_repository.get("pages", first.id).has_value());
}

TEST_F(RepositoryTest, SameIdInTwoKinds) {
    (void)this->_repository.create("journal", "{\"text\":\"day\"}", this->_author, "2026-12-04");
    (void)this->_repository.create("tasks", "{\"text\":\"task\"}", this->_author, "2026-12-04");
    EXPECT_EQ(this->_repository.get("journal", "2026-12-04")->data, "{\"text\":\"day\"}");
    EXPECT_EQ(this->_repository.get("tasks", "2026-12-04")->data, "{\"text\":\"task\"}");
    EXPECT_FALSE(this->_repository.get("calendar", "2026-12-04").has_value());
}

TEST_F(RepositoryTest, CreateTakenId) {
    (void)this->page("welcome", "Welcome");
    tests::storage::expectCode([&](void) {(void)this->page("welcome", "Again");}, ExternalCode::StorageConflict);
    EXPECT_EQ(this->_repository.get("pages", "welcome")->data, "{\"title\":\"Welcome\"}");
}

TEST_F(RepositoryTest, CreateOverADeletedRecord) {
    (void)this->page("welcome", "Welcome");
    (void)this->_repository.remove("pages", "welcome", 1, this->_author);

    const xnote::storage::Record again = this->page("welcome", "Back");

    EXPECT_EQ(again.rev, 3u);
    EXPECT_FALSE(again.deleted);
    EXPECT_EQ(this->_repository.history("pages", "welcome").size(), 3u);
}

TEST_F(RepositoryTest, InvalidKind) {
    for (const std::string& kind: std::vector<std::string>{"", "Pages", "pa-ges", "pages/x", std::string(33, 'a')})
        tests::storage::expectCode([&](void) {(void)this->_repository.create(kind, "{}", this->_author);}, ExternalCode::StorageInvalidKind);
    (void)this->_repository.create(std::string(32, 'a'), "{}", this->_author);
    (void)this->_repository.create("kind_2", "{}", this->_author);
}

TEST_F(RepositoryTest, InvalidId) {
    for (const std::string& id: std::vector<std::string>{".hidden", "a/b", "a:b", "a b", "caf\xc3\xa9", std::string(129, 'a')})
        tests::storage::expectCode([&](void) {(void)this->page(id, "x");}, ExternalCode::StorageInvalidId);
    tests::storage::expectCode([&](void) {(void)this->_repository.get("pages", "");}, ExternalCode::StorageInvalidId);
    (void)this->page(std::string(128, 'a'), "x");
    (void)this->page("A-z_0.9", "x");
}

TEST_F(RepositoryTest, InvalidJson) {
    for (const std::string& data: std::vector<std::string>{"", "[]", "\"text\"", "1", "{", "{\"a\":NaN}", "{\"a\":1}x", "{\"a\":\"\xff\"}"})
        tests::storage::expectCode([&](void) {(void)this->_repository.create("pages", data, this->_author);}, ExternalCode::StorageInvalidJson);
    tests::storage::expectCode([&](void) {(void)this->_repository.create("pages", "{\"a\":\"" + std::string(16 * 1024 * 1024, 'x') + "\"}", this->_author);}, ExternalCode::StorageInvalidJson);
    EXPECT_EQ(this->_repository.list({"pages", "", 0, true}).records.size(), 0u);
}

TEST_F(RepositoryTest, GetMissing) {
    EXPECT_FALSE(this->_repository.get("pages", "missing").has_value());
}

/* ------------------------------- update / remove ------------------------------- */

TEST_F(RepositoryTest, Update) {
    (void)this->page("welcome", "Welcome");

    const xnote::storage::Record record = this->_repository.update("pages", "welcome", "{\"title\":\"Hello\"}", 1, this->_author);

    EXPECT_EQ(record.rev, 2u);
    EXPECT_GE(record.updated, record.created);
    EXPECT_EQ(this->_repository.get("pages", "welcome")->data, "{\"title\":\"Hello\"}");
}

TEST_F(RepositoryTest, UpdateConflict) {
    (void)this->page("welcome", "Welcome");
    (void)this->_repository.update("pages", "welcome", "{\"title\":\"Hello\"}", 1, this->_author);

    const std::string message = tests::storage::expectCode([&](void) {(void)this->_repository.update("pages", "welcome", "{}", 1, this->_author);}, ExternalCode::StorageConflict);

    EXPECT_NE(message.find("current revision 2"), std::string::npos);
    EXPECT_EQ(this->_repository.get("pages", "welcome")->rev, 2u);
}

TEST_F(RepositoryTest, UpdateMissingOrDeleted) {
    tests::storage::expectCode([&](void) {(void)this->_repository.update("pages", "missing", "{}", 1, this->_author);}, ExternalCode::StorageNotFound);
    (void)this->page("welcome", "Welcome");
    (void)this->_repository.remove("pages", "welcome", 1, this->_author);
    tests::storage::expectCode([&](void) {(void)this->_repository.update("pages", "welcome", "{}", 2, this->_author);}, ExternalCode::StorageNotFound);
}

TEST_F(RepositoryTest, Remove) {
    (void)this->page("welcome", "Welcome");

    const xnote::storage::Record record = this->_repository.remove("pages", "welcome", 1, this->_author);
    const std::optional<xnote::storage::Record> read = this->_repository.get("pages", "welcome");

    EXPECT_TRUE(record.deleted);
    EXPECT_EQ(record.rev, 2u);
    ASSERT_TRUE(read.has_value());
    EXPECT_TRUE(read->deleted);
    EXPECT_EQ(read->data, "{\"title\":\"Welcome\"}");
    tests::storage::expectCode([&](void) {(void)this->_repository.remove("pages", "welcome", 2, this->_author);}, ExternalCode::StorageNotFound);
    tests::storage::expectCode([&](void) {(void)this->_repository.remove("pages", "missing", 1, this->_author);}, ExternalCode::StorageNotFound);
}

TEST_F(RepositoryTest, RemoveConflict) {
    (void)this->page("welcome", "Welcome");
    tests::storage::expectCode([&](void) {(void)this->_repository.remove("pages", "welcome", 7, this->_author);}, ExternalCode::StorageConflict);
    EXPECT_FALSE(this->_repository.get("pages", "welcome")->deleted);
}

/* ------------------------------- list ------------------------------- */

TEST_F(RepositoryTest, ListInCreationOrder) {
    (void)this->page("zeta", "Z");
    (void)this->page("alpha", "A");
    (void)this->_repository.create("tasks", "{}", this->_author, "other");

    const xnote::storage::Page page = this->_repository.list({"pages", "", 0, false});

    ASSERT_EQ(page.records.size(), 2u);
    EXPECT_EQ(page.records[0].id, "zeta");
    EXPECT_EQ(page.records[1].id, "alpha");
    EXPECT_EQ(page.next, "");
    EXPECT_EQ(page.rev, 3u);
}

TEST_F(RepositoryTest, ListPages) {
    std::vector<std::string> seen;
    xnote::storage::Query query{"pages", "", 2, false};

    for (int i = 0; i < 5; ++i)
        (void)this->page("p" + std::to_string(i), "x");
    while (true) {
        const xnote::storage::Page page = this->_repository.list(query);

        EXPECT_LE(page.records.size(), 2u);
        for (const xnote::storage::Record& record: page.records)
            seen.push_back(record.id);
        if (page.next.empty()) break; // last page
        query.cursor = page.next;
    }
    EXPECT_EQ(seen, (std::vector<std::string>{"p0", "p1", "p2", "p3", "p4"}));
}

TEST_F(RepositoryTest, ListExactPage) {
    (void)this->page("a", "x");
    (void)this->page("b", "x");

    const xnote::storage::Page page = this->_repository.list({"pages", "", 2, false});

    EXPECT_EQ(page.records.size(), 2u);
    EXPECT_EQ(page.next, "");
}

TEST_F(RepositoryTest, ListDeleted) {
    (void)this->page("a", "x");
    (void)this->page("b", "x");
    (void)this->_repository.remove("pages", "a", 1, this->_author);
    EXPECT_EQ(this->_repository.list({"pages", "", 0, false}).records.size(), 1u);
    EXPECT_EQ(this->_repository.list({"pages", "", 0, true}).records.size(), 2u);
}

TEST_F(RepositoryTest, ListInvalid) {
    for (const std::string& cursor: std::vector<std::string>{"x", "-1", "1.5", std::string(19, '9')})
        tests::storage::expectCode([&](void) {(void)this->_repository.list({"pages", cursor, 0, false});}, ExternalCode::StorageInvalidCursor);
    tests::storage::expectCode([&](void) {(void)this->_repository.list({"Pages", "", 0, false});}, ExternalCode::StorageInvalidKind);
    EXPECT_EQ(this->_repository.list({"pages", "999999", 0, false}).records.size(), 0u);
}

/* ------------------------------- history / revert / purge ------------------------------- */

TEST_F(RepositoryTest, History) {
    const xnote::storage::Author ai{"assistant example", true};

    (void)this->page("welcome", "One");
    (void)this->_repository.update("pages", "welcome", "{\"title\":\"Two\"}", 1, ai);
    (void)this->_repository.remove("pages", "welcome", 2, this->_author);

    const std::vector<xnote::storage::Revision> history = this->_repository.history("pages", "welcome");

    ASSERT_EQ(history.size(), 3u);
    EXPECT_EQ(history[0].rev, 1u);
    EXPECT_EQ(history[0].op, xnote::storage::Op::Create);
    EXPECT_EQ(history[0].data, "{\"title\":\"One\"}");
    EXPECT_EQ(history[0].author.name, "Ada example");
    EXPECT_FALSE(history[0].author.ai);
    EXPECT_EQ(history[1].op, xnote::storage::Op::Update);
    EXPECT_TRUE(history[1].author.ai);
    EXPECT_EQ(history[1].author.name, "assistant example");
    EXPECT_EQ(history[2].op, xnote::storage::Op::Delete);
    EXPECT_EQ(history[2].data, "null");
    EXPECT_EQ(history[2].kind, "pages");
    EXPECT_EQ(history[2].id, "welcome");
    EXPECT_GT(history[2].date, 0);
    EXPECT_TRUE(this->_repository.history("pages", "missing").empty());
}

TEST_F(RepositoryTest, Revert) {
    (void)this->page("welcome", "One");
    (void)this->_repository.update("pages", "welcome", "{\"title\":\"Two\"}", 1, this->_author);

    const xnote::storage::Record record = this->_repository.revert("pages", "welcome", 1, this->_author);

    EXPECT_EQ(record.rev, 3u);
    EXPECT_EQ(record.data, "{\"title\":\"One\"}");
    EXPECT_EQ(this->_repository.get("pages", "welcome")->data, "{\"title\":\"One\"}");
    EXPECT_EQ(this->_repository.history("pages", "welcome").back().op, xnote::storage::Op::Revert);
}

TEST_F(RepositoryTest, RevertUndeletes) {
    (void)this->page("welcome", "One");
    (void)this->_repository.remove("pages", "welcome", 1, this->_author);

    const xnote::storage::Record record = this->_repository.revert("pages", "welcome", 1, this->_author);

    EXPECT_FALSE(record.deleted);
    EXPECT_FALSE(this->_repository.get("pages", "welcome")->deleted);
    tests::storage::expectCode([&](void) {(void)this->_repository.revert("pages", "welcome", 2, this->_author);}, ExternalCode::StorageNotFound); // a delete has no data
    tests::storage::expectCode([&](void) {(void)this->_repository.revert("pages", "welcome", 9, this->_author);}, ExternalCode::StorageNotFound);
    tests::storage::expectCode([&](void) {(void)this->_repository.revert("pages", "missing", 1, this->_author);}, ExternalCode::StorageNotFound);
}

TEST_F(RepositoryTest, Purge) {
    (void)this->page("welcome", "v1");
    for (std::uint64_t rev = 1; rev < 5; ++rev)
        (void)this->_repository.update("pages", "welcome", "{\"title\":\"v" + std::to_string(rev + 1) + "\"}", rev, this->_author);
    EXPECT_EQ(this->_repository.purge("pages", "welcome", 2), 3u);

    const std::vector<xnote::storage::Revision> history = this->_repository.history("pages", "welcome");

    ASSERT_EQ(history.size(), 2u);
    EXPECT_EQ(history[0].rev, 4u);
    EXPECT_EQ(history[1].rev, 5u);
    EXPECT_EQ(this->_repository.purge("pages", "welcome", 0), 1u); // the last one always stays
    EXPECT_EQ(this->_repository.history("pages", "welcome").size(), 1u);
    tests::storage::expectCode([&](void) {(void)this->_repository.revert("pages", "welcome", 1, this->_author);}, ExternalCode::StorageNotFound);
    tests::storage::expectCode([&](void) {(void)this->_repository.purge("pages", "missing", 1);}, ExternalCode::StorageNotFound);
}

/* ------------------------------- edges ------------------------------- */

TEST_F(RepositoryTest, Edges) {
    const xnote::storage::Ref from{"pages", "welcome"};

    this->_repository.setEdges(from, "link", {{"pages", "setup"}, {"pages", "not-written-yet"}, {"pages", "setup"}});
    this->_repository.setEdges(from, "tag", {{"tags", "intro"}});

    std::vector<xnote::storage::Edge> edges = this->_repository.getEdges(from);

    ASSERT_EQ(edges.size(), 3u);
    EXPECT_EQ(edges[0].kind, "link");
    EXPECT_EQ(edges[0].to.id, "not-written-yet");
    EXPECT_EQ(edges[1].to.id, "setup");
    EXPECT_EQ(edges[2].kind, "tag");
    EXPECT_EQ(edges[2].from.kind, "pages");
    EXPECT_EQ(edges[2].from.id, "welcome");
    this->_repository.setEdges(from, "link", {{"pages", "other"}}); // replaces the links only
    edges = this->_repository.getEdges(from);
    ASSERT_EQ(edges.size(), 2u);
    EXPECT_EQ(edges[0].to.id, "other");
    this->_repository.setEdges(from, "link", {});
    EXPECT_EQ(this->_repository.getEdges(from).size(), 1u);
}

TEST_F(RepositoryTest, Backlinks) {
    this->_repository.setEdges({"pages", "a"}, "link", {{"pages", "target"}});
    this->_repository.setEdges({"journal", "2026-12-04"}, "link", {{"pages", "target"}});
    this->_repository.setEdges({"pages", "b"}, "link", {{"tasks", "target"}});

    const std::vector<xnote::storage::Edge> backlinks = this->_repository.getBacklinks({"pages", "target"});

    ASSERT_EQ(backlinks.size(), 2u);
    EXPECT_EQ(backlinks[0].from.kind, "journal");
    EXPECT_EQ(backlinks[1].from.id, "a");
    EXPECT_TRUE(this->_repository.getBacklinks({"pages", "nobody"}).empty());
}

TEST_F(RepositoryTest, EdgesInvalid) {
    tests::storage::expectCode([&](void) {this->_repository.setEdges({"pages", "a"}, "Link", {});}, ExternalCode::StorageInvalidKind);
    tests::storage::expectCode([&](void) {this->_repository.setEdges({"pages", "a"}, "link", {{"pages", "a/b"}});}, ExternalCode::StorageInvalidId);
    tests::storage::expectCode([&](void) {(void)this->_repository.getEdges({"", "a"});}, ExternalCode::StorageInvalidKind);
    tests::storage::expectCode([&](void) {(void)this->_repository.getBacklinks({"pages", ""});}, ExternalCode::StorageInvalidId);
}

/* ------------------------------- changes ------------------------------- */

TEST_F(RepositoryTest, Changes) {
    EXPECT_EQ(this->_repository.getChangeNumber(), 0u);
    (void)this->page("welcome", "One");
    (void)this->_repository.update("pages", "welcome", "{}", 1, this->_author);
    tests::storage::expectCode([&](void) {(void)this->_repository.update("pages", "welcome", "{}", 1, this->_author);}, ExternalCode::StorageConflict);
    (void)this->_repository.remove("pages", "welcome", 2, this->_author);
    (void)this->_repository.revert("pages", "welcome", 1, this->_author);
    this->_repository.setEdges({"pages", "welcome"}, "link", {{"pages", "x"}}); // not a record write

    const std::vector<xnote::storage::Change> changes = this->_repository.takeChanges();

    EXPECT_EQ(this->_repository.getChangeNumber(), 4u);
    ASSERT_EQ(changes.size(), 4u);
    EXPECT_EQ(changes[0].op, xnote::storage::Op::Create);
    EXPECT_EQ(changes[1].op, xnote::storage::Op::Update);
    EXPECT_EQ(changes[2].op, xnote::storage::Op::Delete);
    EXPECT_EQ(changes[3].op, xnote::storage::Op::Revert);
    EXPECT_EQ(changes[3].kind, "pages");
    EXPECT_EQ(changes[3].id, "welcome");
    EXPECT_EQ(changes[3].rev, 4u);
    EXPECT_EQ(changes[3].number, 4u);
    EXPECT_EQ(changes[0].author.name, "Ada example");
    EXPECT_TRUE(this->_repository.takeChanges().empty());
}

TEST_F(RepositoryTest, ChangeNumberKeptInTheBase) {
    (void)this->page("welcome", "One");
    this->_base.close();
    this->_base.open();
    EXPECT_EQ(this->_repository.getChangeNumber(), 1u);
    EXPECT_EQ(this->_repository.get("pages", "welcome")->rev, 1u);
}

/* ------------------------------- base state ------------------------------- */

TEST_F(RepositoryTest, ClosedBase) {
    this->_base.close();
    tests::storage::expectCode([&](void) {(void)this->_repository.get("pages", "a");}, ExternalCode::StorageBaseClosed);
    tests::storage::expectCode([&](void) {(void)this->page("a", "x");}, ExternalCode::StorageBaseClosed);
    tests::storage::expectCode([&](void) {(void)this->_repository.getChangeNumber();}, ExternalCode::StorageBaseClosed);
}

TEST_F(RepositoryTest, ReadOnlyBase) {
    (void)this->page("welcome", "One");
    this->_base.close();
    this->_base.open(true);
    EXPECT_TRUE(this->_repository.get("pages", "welcome").has_value());
    EXPECT_EQ(this->_repository.list({"pages", "", 0, false}).records.size(), 1u);
    tests::storage::expectCode([&](void) {(void)this->page("other", "x");}, ExternalCode::StorageReadOnly);
    tests::storage::expectCode([&](void) {(void)this->_repository.update("pages", "welcome", "{}", 1, this->_author);}, ExternalCode::StorageReadOnly);
    tests::storage::expectCode([&](void) {(void)this->_repository.remove("pages", "welcome", 1, this->_author);}, ExternalCode::StorageReadOnly);
    tests::storage::expectCode([&](void) {(void)this->_repository.revert("pages", "welcome", 1, this->_author);}, ExternalCode::StorageReadOnly);
    tests::storage::expectCode([&](void) {(void)this->_repository.purge("pages", "welcome", 1);}, ExternalCode::StorageReadOnly);
    tests::storage::expectCode([&](void) {this->_repository.setEdges({"pages", "welcome"}, "link", {});}, ExternalCode::StorageReadOnly);
}
