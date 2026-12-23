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
##  @file BaseStore.cpp

File Description:
##  Unit tests of the BaseStore: the Notebook kinds are validated and linked, the other kinds go straight to the repository
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/core/base/BaseStore.hpp"
#include "xnote/storage/Base.hpp"
#include "tools/ExpectCode.hpp"
#include "tools/TempDir.hpp"
#include <gtest/gtest.h>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

using Code = utils::exception::ExternalCode;

/* ------------------------------- fixture ------------------------------- */

namespace {

class BaseStoreTest: public ::testing::Test {
    protected:
        tests::tools::TempDir _dir;
        std::unique_ptr<xnote::storage::BaseWorker> _worker;
        std::unique_ptr<xnote::core::BaseStore> _store;
        xnote::storage::Author _me;

        void open(const xnote::storage::Mode mode)
        {
            xnote::storage::Base::create(this->_dir / "base", mode, "Test");
            this->_worker = std::make_unique<xnote::storage::BaseWorker>(this->_dir / "base");
            this->_store = std::make_unique<xnote::core::BaseStore>(*this->_worker);
        }

        void TearDown(void) override
        {
            this->_store.reset();
            this->_worker.reset();
        }

        std::vector<xnote::storage::Edge> backlinks(const std::string& id)
        {
            return this->_worker->submit([id](xnote::storage::Repository& repository) {return repository.getBacklinks(xnote::storage::Ref{"pages", id});}).get();
        }
};

} // namespace

/* ------------------------------- Notebook kinds ------------------------------- */

TEST_F(BaseStoreTest, NotebookWriteIsValidated) {
    this->open(xnote::storage::Mode::Notebook);

    tests::tools::expectCode([&] {(void)this->_store->create("pages", "", "{}", this->_me);}, Code::NotebookInvalid);
    EXPECT_TRUE(this->_store->list(xnote::storage::Query{.kind = "pages"}).records.empty());
}

TEST_F(BaseStoreTest, NotebookWriteIsNormalized) {
    this->open(xnote::storage::Mode::Notebook);

    const xnote::storage::Record record = this->_store->create("pages", "home", R"({"title":"  Home "})", this->_me);

    EXPECT_EQ(record.id, "home");
    EXPECT_NE(record.data.find(R"("title":"Home")"), std::string::npos) << record.data;
}

TEST_F(BaseStoreTest, LinksBecomeEdges) {
    this->open(xnote::storage::Mode::Notebook);

    (void)this->_store->create("pages", "a", R"({"title":"A","body":"to [[B]]"})", this->_me);
    (void)this->_store->create("pages", "b", R"({"title":"B"})", this->_me);

    const std::vector<xnote::storage::Edge> edges = this->backlinks("b");

    ASSERT_EQ(edges.size(), 1u);
    EXPECT_EQ(edges[0].from.id, "a");
    EXPECT_EQ(edges[0].kind, "link");
}

TEST_F(BaseStoreTest, UpdateAndRemoveGoThroughTheNotebook) {
    this->open(xnote::storage::Mode::Notebook);

    const xnote::storage::Record created = this->_store->create("pages", "a", R"({"title":"A"})", this->_me);

    tests::tools::expectCode([&] {(void)this->_store->update("pages", "a", "{}", created.rev, this->_me);}, Code::NotebookInvalid);

    const xnote::storage::Record updated = this->_store->update("pages", "a", R"({"title":"A2"})", created.rev, this->_me);

    EXPECT_EQ(updated.rev, created.rev + 1);
    tests::tools::expectCode([&] {(void)this->_store->update("pages", "a", R"({"title":"A3"})", created.rev, this->_me);}, Code::StorageConflict);

    const xnote::storage::Record removed = this->_store->remove("pages", "a", updated.rev, this->_me);

    EXPECT_TRUE(removed.deleted);
    EXPECT_TRUE(this->_store->list(xnote::storage::Query{.kind = "pages"}).records.empty());
}

TEST_F(BaseStoreTest, JournalWithoutIdTakesItsDate) {
    this->open(xnote::storage::Mode::Notebook);

    const xnote::storage::Record record = this->_store->create("journal", "", R"({"date":"2026-12-04","body":"fake day"})", this->_me);

    EXPECT_EQ(record.id, "2026-12-04");
}

/* ------------------------------- other kinds ------------------------------- */

TEST_F(BaseStoreTest, OtherKindsOfANotebookGoStraightToTheStore) {
    this->open(xnote::storage::Mode::Notebook);

    // Not a Notebook kind: no validation, the repository keeps the object as it is
    const xnote::storage::Record record = this->_store->create("entities", "e1", "{}", this->_me);

    EXPECT_EQ(record.id, "e1");
    EXPECT_EQ(record.data, "{}");
}

TEST_F(BaseStoreTest, OtherModesAreNotValidatedAsNotebook) {
    this->open(xnote::storage::Mode::Profiler);

    EXPECT_EQ(this->_store->create("pages", "p", "{}", this->_me).data, "{}");
}

/* ------------------------------- reads and events ------------------------------- */

TEST_F(BaseStoreTest, ReadsAndLists) {
    this->open(xnote::storage::Mode::Notebook);

    (void)this->_store->create("pages", "a", R"({"title":"A"})", this->_me);

    ASSERT_TRUE(this->_store->get("pages", "a").has_value());
    EXPECT_FALSE(this->_store->get("pages", "zz").has_value());
    EXPECT_EQ(this->_store->list(xnote::storage::Query{.kind = "pages"}).records.size(), 1u);
}

TEST_F(BaseStoreTest, EachWriteReachesTheListener) {
    this->open(xnote::storage::Mode::Notebook);

    std::atomic<int> changes = 0;
    this->_store->setListener([&changes](const xnote::storage::Change&) {++changes;});

    const xnote::storage::Record record = this->_store->create("pages", "a", R"({"title":"A"})", this->_me);
    (void)this->_store->update("pages", "a", R"({"title":"A2"})", record.rev, this->_me);
    (void)this->_store->get("pages", "a"); // a read is not a change
    this->_store.reset();
    this->_worker.reset(); // the worker publishes before it ends
    EXPECT_EQ(changes.load(), 2);
}
