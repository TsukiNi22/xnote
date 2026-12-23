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
##  @file Routes.cpp
File Description:
##  Tests of the graph, history, revert, restore, trash and purge routes on a real Open base and a real sealed base
\**************************************************************/
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/SealedTest.hpp"
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/api/routes/HistoryRoutes.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/storage/TempBase.hpp"
#include "xnote/api/routes/GraphRoutes.hpp"
#include "xnote/core/base/BaseStore.hpp"
#include "xnote/server/Router.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/storage/Sql.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/api/Api.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <thread>
#include <chrono>
#include <future>
#include <memory>
#include <string>
#include <vector>

using Method = xnote::server::Method;

/* ------------------------------- fixture ------------------------------- */

namespace {

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

// The base of the test: Open (false) or sealed (true), both in Notebook mode
class RoutesTest: public ::testing::TestWithParam<bool> {
    protected:
        std::unique_ptr<tests::storage::TempBase> _temp;
        std::unique_ptr<xnote::storage::BaseWorker> _worker;
        std::unique_ptr<xnote::core::BaseStore> _store;
        xnote::server::Router _router;
        xnote::api::Api _api;
        std::unique_ptr<xnote::api::GraphRoutes> _graph;
        std::unique_ptr<xnote::api::HistoryRoutes> _history;
        std::vector<std::string> _events;
        xnote::storage::Author _me = {"Ada example", false};

        void open(const bool readOnly = false, const xnote::storage::Mode mode = xnote::storage::Mode::Notebook)
        {
            xnote::api::BaseInfo info;

            if (GetParam()) {
                xnote::storage::sealed::CreateSpec spec = tests::sealed::spec();

                spec.mode = mode;
                this->_temp = std::make_unique<tests::storage::TempBase>(true);
                this->_worker = xnote::storage::BaseWorker::createSealed(this->_temp->getFolder(), spec, tests::sealed::secret(tests::sealed::REAL), nullptr);
                info.kind = "sealed";
            } else {
                this->_temp = std::make_unique<tests::storage::TempBase>(true);
                xnote::storage::Base::create(this->_temp->getFolder(), mode, "Notes example");
                this->_worker = std::make_unique<xnote::storage::BaseWorker>(this->_temp->getFolder());
            }
            this->_store = std::make_unique<xnote::core::BaseStore>(*this->_worker);
            info.id = "main";
            info.name = "Notes example";
            info.mode = mode == xnote::storage::Mode::Notebook ? "notebook" : mode == xnote::storage::Mode::Vault ? "vault" : "profiler";
            info.readOnly = readOnly;
            this->_graph = std::make_unique<xnote::api::GraphRoutes>(this->_api);
            this->_history = std::make_unique<xnote::api::HistoryRoutes>(this->_api);
            this->_history->setPublisher([this](const std::string_view type, const std::string_view json) {this->_events.push_back(std::string(type) + " " + std::string(json));});
            this->_api.install(this->_router);
            this->_graph->install(this->_router);
            this->_history->install(this->_router);
            this->_api.addBase(info, *this->_store);
        }

        void TearDown(void) override
        {
            if (this->_history) this->_history->end();
            this->_history.reset();
            this->_graph.reset();
            this->_store.reset();
            this->_worker.reset();
        }

        xnote::server::Response call(const Method method, const std::string& target, const std::string& body = "", const std::string& match = "")
        {
            xnote::server::Request request;
            const std::size_t mark = target.find('?');

            request.method = method;
            request.path = "/api/v1" + target.substr(0, mark);
            if (mark != std::string::npos) {
                std::size_t from = mark + 1;

                while (from < target.size()) {
                    std::size_t to = target.find('&', from);
                    const std::string pair = target.substr(from, to == std::string::npos ? std::string::npos : to - from);
                    const std::size_t eq = pair.find('=');

                    request.query[pair.substr(0, eq)] = eq == std::string::npos ? "" : pair.substr(eq + 1);
                    if (to == std::string::npos) break;
                    from = to + 1;
                }
            }
            request.body = body;
            if (!match.empty()) request.headers["if-match"] = match;
            return this->_router.dispatch(request);
        }

        xnote::storage::Record page(const std::string& id, const std::string& title, const std::string& body = "") {return this->_store->create("pages", id, "{\"title\":\"" + title + "\",\"body\":\"" + body + "\"}", this->_me);};

        xnote::storage::Record rewrite(const xnote::storage::Record& record, const std::string& title, const std::string& body = "") {return this->_store->update(record.kind, record.id, "{\"title\":\"" + title + "\",\"body\":\"" + body + "\"}", record.rev, this->_me);};

        // Waits until the worker has nothing to save (a sealed base saves 250 ms after a write)
        void settle(void)
        {
            xnote::storage::BaseWorker* worker = this->_worker.get();

            for (int i = 0; i < 300; ++i) {
                if (!worker->submit([worker](xnote::storage::Repository&) {return worker->getBase().isDirty();}).get()) return;
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            FAIL() << "the base was never saved";
        }

        // The state of the last purge once it ended
        std::string endOfPurge(void)
        {
            for (int i = 0; i < 400; ++i) {
                const std::string body = this->call(Method::Get, "/b/main/purge").body;

                if (has(body, "\"state\":\"done\"") || has(body, "\"state\":\"failed\"")) return body;
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            return "no end";
        }

        std::size_t edgesFrom(const std::string& id)
        {
            return this->_worker->submit([id](xnote::storage::Repository& repository) {return repository.getEdges({"pages", id}).size();}).get();
        }
};

}

INSTANTIATE_TEST_SUITE_P(Bases, RoutesTest, ::testing::Bool(), [](const ::testing::TestParamInfo<bool>& info) {return info.param ? std::string("Sealed") : std::string("Open");});

/* ------------------------------- graph ------------------------------- */

TEST_P(RoutesTest, TheGraphHasTheNodesTheEdgesAndTheCategories) {
    this->open();
    (void)this->page("home", "Home", "see [[Guide]] and [[Ghost]]");
    (void)this->page("guide", "Guide");
    (void)this->page("alone", "Alone");
    const xnote::server::Response response = this->call(Method::Get, "/b/main/graph");

    ASSERT_EQ(response.status, 200) << response.body;
    EXPECT_TRUE(has(response.body, "\"id\":\"pages:home\""));
    EXPECT_TRUE(has(response.body, "\"mode\":\"notebook\""));
    EXPECT_TRUE(has(response.body, "\"category\":\"orphan\""));
    EXPECT_TRUE(has(response.body, "\"category\":\"missing\""));
    EXPECT_TRUE(has(response.body, "\"from\":\"pages:home\",\"to\":\"pages:guide\",\"kind\":\"link\",\"weak\":false"));
    EXPECT_TRUE(has(response.body, "\"truncated\":false"));
    EXPECT_TRUE(has(response.body, "\"total\":{\"nodes\":4,\"edges\":2}"));
}

TEST_P(RoutesTest, TheGraphFiltersAreRead) {
    this->open();
    (void)this->page("a", "A", "[[B]]");
    (void)this->page("b", "B", "[[C]]");
    (void)this->page("c", "C");
    const std::string folded = this->call(Method::Get, "/b/main/graph?view=categories").body;
    const std::string around = this->call(Method::Get, "/b/main/graph?around=pages:a&depth=1").body;
    const std::string only = this->call(Method::Get, "/b/main/graph?categories=page").body;

    EXPECT_TRUE(has(folded, "\"id\":\"category:page\""));
    EXPECT_TRUE(has(folded, "\"count\":3"));
    EXPECT_TRUE(has(around, "\"id\":\"pages:b\""));
    EXPECT_FALSE(has(around, "\"id\":\"pages:c\""));
    EXPECT_TRUE(has(only, "\"id\":\"pages:a\""));
    EXPECT_EQ(this->call(Method::Get, "/b/main/graph?categories=orphan").status, 400); // no orphan in this base: not a category of it
    EXPECT_EQ(this->call(Method::Get, "/b/main/graph?around=pages:nope").status, 404);
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/graph?around=pages:nope").body, "graph.node_not_found"));
    EXPECT_EQ(this->call(Method::Get, "/b/main/graph?view=cards").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/graph?depth=2").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/graph?limit=0").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/graph?categories=nothing").status, 400);
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/graph?limit=x").body, "graph.invalid_query"));
    EXPECT_EQ(this->call(Method::Get, "/b/nope/graph").status, 404);
}

TEST_P(RoutesTest, ADeletedPageLeavesTheGraphAndComesBackWithItsLinks) {
    this->open();
    (void)this->page("a", "A", "[[B]]");
    const xnote::storage::Record b = this->page("b", "B");

    (void)this->_store->remove("pages", "b", b.rev, this->_me);
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/graph").body, "\"category\":\"missing\""));
    ASSERT_EQ(this->call(Method::Post, "/b/main/pages/b/revert", R"({"author":"Ada example"})", "2").status, 200);
    const std::string back = this->call(Method::Get, "/b/main/graph").body;

    EXPECT_FALSE(has(back, "\"category\":\"missing\""));
    EXPECT_TRUE(has(back, "\"from\":\"pages:a\",\"to\":\"pages:b\""));
}

TEST_P(RoutesTest, AVaultBaseHasNoGraph) {
    this->open(false, xnote::storage::Mode::Vault);
    const xnote::server::Response response = this->call(Method::Get, "/b/main/graph");

    EXPECT_EQ(response.status, 404);
    EXPECT_TRUE(has(response.body, "graph.unsupported"));
}

TEST_P(RoutesTest, AThousandPagesAreServedWithinTheBudget) {
    this->open();
    xnote::storage::BaseWorker* worker = this->_worker.get();

    worker->submit([](xnote::storage::Repository& repository) {
        for (int i = 0; i < 1000; ++i) {
            const std::string id = "p" + std::to_string(i);

            (void)repository.create("pages", "{\"title\":\"Page " + std::to_string(i) + "\",\"folder\":\"F" + std::to_string(i % 10) + "\",\"tags\":[\"t" + std::to_string(i % 25) + "\"]}", {"Ada example", false}, id);
            if (i > 0) repository.setEdges({"pages", id}, "link", {{"pages", "p" + std::to_string(i / 2)}});
        }
    }).get();
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    const xnote::server::Response all = this->call(Method::Get, "/b/main/graph");
    const xnote::server::Response folded = this->call(Method::Get, "/b/main/graph?view=categories");
    const xnote::server::Response around = this->call(Method::Get, "/b/main/graph?around=pages:p500&depth=2&limit=50");
    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();

    std::cout << "[graph] 1000 pages on a " << (GetParam() ? "sealed" : "open") << " base, three requests: " << ms << " ms" << std::endl;
    ASSERT_EQ(all.status, 200);
    EXPECT_TRUE(has(all.body, "\"total\":{\"nodes\":1035,\"edges\":2999}")) << all.body.substr(all.body.size() - 80);
    EXPECT_TRUE(has(folded.body, "\"id\":\"category:page\""));
    EXPECT_FALSE(has(folded.body, "\"id\":\"pages:p1\""));
    EXPECT_TRUE(has(around.body, "\"truncated\":true"));
    EXPECT_LT(ms, 5000);
}

/* ------------------------------- history ------------------------------- */

TEST_P(RoutesTest, TheHistoryIsListedNewestFirstAndPaged) {
    this->open();
    xnote::storage::Record record = this->page("a", "One");

    record = this->rewrite(record, "Two");
    record = this->rewrite(record, "Three");
    const xnote::server::Response all = this->call(Method::Get, "/b/main/pages/a/history");

    ASSERT_EQ(all.status, 200) << all.body;
    EXPECT_LT(all.body.find("\"rev\":3"), all.body.find("\"rev\":1"));
    EXPECT_TRUE(has(all.body, "\"author\":\"Ada example\",\"ai\":false,\"op\":\"create\""));
    EXPECT_TRUE(has(all.body, "\"next\":null"));
    const xnote::server::Response first = this->call(Method::Get, "/b/main/pages/a/history?limit=2");

    EXPECT_TRUE(has(first.body, "\"next\":\"2\""));
    EXPECT_FALSE(has(first.body, "\"op\":\"create\""));
    const xnote::server::Response rest = this->call(Method::Get, "/b/main/pages/a/history?limit=2&cursor=2");

    EXPECT_TRUE(has(rest.body, "\"op\":\"create\""));
    EXPECT_TRUE(has(rest.body, "\"next\":null"));
    EXPECT_EQ(this->call(Method::Get, "/b/main/pages/nope/history").status, 404);
    EXPECT_EQ(this->call(Method::Get, "/b/main/pages/a/history?cursor=x").status, 400);
}

TEST_P(RoutesTest, OneRevisionComesWithItsSnapshot) {
    this->open();
    xnote::storage::Record record = this->page("a", "One");

    record = this->rewrite(record, "Two");
    const xnote::server::Response first = this->call(Method::Get, "/b/main/pages/a/history/1");

    ASSERT_EQ(first.status, 200) << first.body;
    EXPECT_TRUE(has(first.body, "\"title\":\"One\""));
    EXPECT_TRUE(has(first.body, "\"op\":\"create\""));
    EXPECT_TRUE(has(first.body, "\"rev\":2}")); // the current revision closes the answer
    EXPECT_EQ(this->call(Method::Get, "/b/main/pages/a/history/9").status, 404);
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/pages/a/history/9").body, "storage.revision_not_found"));
    EXPECT_EQ(this->call(Method::Get, "/b/main/pages/a/history/x").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/pages/nope/history/1").status, 404);
}

/* ------------------------------- revert ------------------------------- */

TEST_P(RoutesTest, ARevertWritesANewRevisionAndKeepsTheLinksRight) {
    this->open();
    xnote::storage::Record record = this->page("one", "One", "goes to [[Two]]");

    (void)this->page("two", "Two");
    record = this->rewrite(record, "Uno", "no link now");
    ASSERT_EQ(this->edgesFrom("one"), 0u);
    const xnote::server::Response response = this->call(Method::Post, "/b/main/pages/one/revert", R"({"author":"Bob example","rev":1})", "2");

    ASSERT_EQ(response.status, 200) << response.body;
    EXPECT_TRUE(has(response.body, "\"title\":\"One\""));
    EXPECT_TRUE(has(response.body, "\"rev\":3"));
    EXPECT_EQ(this->edgesFrom("one"), 1u); // the [[Two]] link is indexed again
    const xnote::server::Response history = this->call(Method::Get, "/b/main/pages/one/history");

    EXPECT_TRUE(has(history.body, "\"author\":\"Bob example\",\"ai\":false,\"op\":\"revert\""));
    EXPECT_TRUE(has(history.body, "\"op\":\"create\"")); // nothing of the past is removed
}

TEST_P(RoutesTest, ARevertWithoutARevisionTakesTheLatestOneThatIsNotADeletion) {
    this->open();
    xnote::storage::Record record = this->page("a", "One");

    record = this->rewrite(record, "Two");
    const xnote::server::Response noop = this->call(Method::Post, "/b/main/pages/a/revert", "{}", "2");

    EXPECT_EQ(noop.status, 200);
    EXPECT_TRUE(has(noop.body, "\"rev\":2")); // a live record is already at it: nothing written
    EXPECT_FALSE(has(this->call(Method::Get, "/b/main/pages/a/history").body, "\"op\":\"revert\""));
    const xnote::server::Response same = this->call(Method::Post, "/b/main/pages/a/revert", R"({"rev":2})", "2");

    EXPECT_TRUE(has(same.body, "\"rev\":2"));
}

TEST_P(RoutesTest, ARevertIsRefusedWithoutOrWithAStaleIfMatch) {
    this->open();
    xnote::storage::Record record = this->page("a", "One");

    record = this->rewrite(record, "Two");
    EXPECT_EQ(this->call(Method::Post, "/b/main/pages/a/revert", R"({"rev":1})").status, 428);
    const xnote::server::Response stale = this->call(Method::Post, "/b/main/pages/a/revert", R"({"rev":1})", "1");

    EXPECT_EQ(stale.status, 409);
    EXPECT_TRUE(has(stale.body, "storage.conflict"));
    EXPECT_TRUE(has(stale.body, "\"rev\":2"));
    EXPECT_EQ(this->call(Method::Post, "/b/main/pages/a/revert", R"({"rev":1})", "x").status, 400);
}

TEST_P(RoutesTest, ARevertOfABadRevisionOrBodyIsRefused) {
    this->open();
    xnote::storage::Record record = this->page("a", "One");

    (void)this->_store->remove("pages", "a", record.rev, this->_me);
    EXPECT_EQ(this->call(Method::Post, "/b/main/pages/a/revert", R"({"rev":2})", "2").status, 400); // the deletion itself
    EXPECT_EQ(this->call(Method::Post, "/b/main/pages/a/revert", R"({"rev":9})", "2").status, 404);
    EXPECT_EQ(this->call(Method::Post, "/b/main/pages/a/revert", R"({"rev":0})", "2").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/b/main/pages/a/revert", R"({"rev":"1"})", "2").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/b/main/pages/a/revert", R"([])", "2").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/b/main/pages/nope/revert", "{}", "1").status, 404);
    EXPECT_EQ(this->call(Method::Post, "/b/main/graph/a/revert", "{}", "1").status, 400); // not a kind
}

TEST_P(RoutesTest, ADeletedRecordIsRestoredWithItsDataAndItsLinks) {
    this->open();
    xnote::storage::Record record = this->page("a", "One", "see [[B]]");
    xnote::server::Response trash;

    (void)this->page("b", "B");
    ASSERT_EQ(this->edgesFrom("a"), 1u);
    (void)this->_store->remove("pages", "a", record.rev, this->_me);
    EXPECT_EQ(this->edgesFrom("a"), 0u);
    trash = this->call(Method::Get, "/b/main/trash");
    ASSERT_EQ(trash.status, 200) << trash.body;
    EXPECT_TRUE(has(trash.body, "\"kind\":\"pages\",\"id\":\"a\",\"rev\":2"));
    EXPECT_TRUE(has(trash.body, "\"label\":\"One\""));
    EXPECT_TRUE(has(trash.body, "\"author\":\"Ada example\""));
    const xnote::server::Response restored = this->call(Method::Post, "/b/main/pages/a/revert", R"({"author":"Ada example"})", "2");

    ASSERT_EQ(restored.status, 200) << restored.body;
    EXPECT_TRUE(has(restored.body, "\"title\":\"One\""));
    EXPECT_TRUE(has(restored.body, "\"rev\":3"));
    EXPECT_EQ(this->edgesFrom("a"), 1u);
    EXPECT_EQ(this->call(Method::Get, "/b/main/pages/a").status, 200);
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/trash").body, "\"data\":[]"));
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/pages/a/history").body, "\"op\":\"revert\""));
}

TEST_P(RoutesTest, TheTrashCanBeFilteredByKindAndPaged) {
    this->open();
    for (const char* id: {"a", "b", "c"}) {
        const xnote::storage::Record record = this->page(id, id);

        (void)this->_store->remove("pages", id, record.rev, this->_me);
    }
    const xnote::storage::Record task = this->_store->create("tasks", "t", R"({"title":"Write"})", this->_me);

    (void)this->_store->remove("tasks", "t", task.rev, this->_me);
    const xnote::server::Response first = this->call(Method::Get, "/b/main/trash?limit=2");

    EXPECT_TRUE(has(first.body, "\"id\":\"t\"")); // the last one deleted comes first
    EXPECT_TRUE(has(first.body, "\"next\":\"2\""));
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/trash?limit=2&cursor=2").body, "\"next\":null"));
    EXPECT_FALSE(has(this->call(Method::Get, "/b/main/trash?kind=pages").body, "\"kind\":\"tasks\""));
    EXPECT_EQ(this->call(Method::Get, "/b/main/trash?kind=BAD").status, 400);
}

TEST_P(RoutesTest, ARevertSendsAChangeEventWithTheRevertOp) {
    this->open();
    std::vector<std::string> changes;
    xnote::storage::Record record = this->page("a", "One");

    this->settle(); // the create event of the page is delivered before the listener of the test replaces the one of the api
    this->_store->setListener([&changes](const xnote::storage::Change& change) {changes.push_back(std::to_string(static_cast<int>(change.op)) + change.id);});
    record = this->rewrite(record, "Two");
    ASSERT_EQ(this->call(Method::Post, "/b/main/pages/a/revert", R"({"rev":1})", "2").status, 200);
    this->settle();
    ASSERT_EQ(changes.size(), 2u);
    EXPECT_EQ(changes[1], std::to_string(static_cast<int>(xnote::storage::Op::Revert)) + "a");
}

/* ------------------------------- read-only ------------------------------- */

TEST_P(RoutesTest, AReadOnlyBaseReadsButNeverRewritesOrPurges) {
    this->open();
    (void)this->page("a", "One");
    this->_api.removeBase("main");
    xnote::api::BaseInfo info;

    info.id = "main";
    info.mode = "notebook";
    info.readOnly = true;
    this->_api.addBase(info, *this->_store);
    EXPECT_EQ(this->call(Method::Get, "/b/main/graph").status, 200);
    EXPECT_EQ(this->call(Method::Get, "/b/main/pages/a/history").status, 200);
    EXPECT_EQ(this->call(Method::Get, "/b/main/pages/a/history/1").status, 200);
    EXPECT_EQ(this->call(Method::Get, "/b/main/trash").status, 200);
    EXPECT_EQ(this->call(Method::Get, "/b/main/purge").status, 200);
    for (const char* target: {"/b/main/pages/a/revert", "/b/main/purge/plan", "/b/main/purge"}) {
        const xnote::server::Response response = this->call(Method::Post, target, R"({"keep":1})", "1");

        EXPECT_EQ(response.status, 403) << target;
        EXPECT_TRUE(has(response.body, "storage.read_only")) << target;
    }
}

TEST_P(RoutesTest, TheNamesOfTheRoutesAreNotKinds) {
    this->open();
    for (const char* kind: {"graph", "trash", "purge", "settings"}) {
        EXPECT_EQ(this->call(Method::Get, std::string("/b/main/") + kind + "/x").status == 200, false) << kind;
        EXPECT_EQ(this->call(Method::Put, std::string("/b/main/") + kind + "/x", R"({"data":{}})", "1").status, 400) << kind;
    }
    EXPECT_EQ(this->call(Method::Get, "/b/main/settings").status, 400);
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/settings").body, "storage.invalid_kind"));
    // the content settings are the record `settings` / `content`: the generic record routes never reach it
    for (const Method method: {Method::Patch, Method::Delete}) { // GET and PUT of it are the routes of the content settings
        const xnote::server::Response response = this->call(method, "/b/main/settings/content", R"({"data":{"author":{"lang":"en"}}})", "1");

        EXPECT_EQ(response.status, 400);
        EXPECT_TRUE(has(response.body, "storage.invalid_kind"));
    }
    const xnote::server::Response create = this->call(Method::Post, "/b/main/settings", R"({"id":"content","data":{}})");

    EXPECT_EQ(create.status, 400);
    EXPECT_TRUE(has(create.body, "storage.invalid_kind"));
    EXPECT_FALSE(this->_store->get("settings", "content").has_value());
}

/* ------------------------------- purge ------------------------------- */

TEST_P(RoutesTest, ThePlanCountsWhatAPurgeWouldRemoveAndWritesNothing) {
    this->open();
    xnote::storage::Record record = this->page("a", "v0");

    for (int i = 1; i < 12; ++i)
        record = this->rewrite(record, "v" + std::to_string(i));
    this->settle();
    const xnote::server::Response plan = this->call(Method::Post, "/b/main/purge/plan", R"({"keep":2})");

    ASSERT_EQ(plan.status, 200) << plan.body;
    EXPECT_TRUE(has(plan.body, "\"revisions\":10,\"records\":0,\"size\":"));
    EXPECT_TRUE(has(plan.body, "\"backup\":false"));
    EXPECT_EQ(this->_worker->submit([](xnote::storage::Repository& repository) {return repository.history("pages", "a").size();}).get(), 12u);
    EXPECT_TRUE(has(this->call(Method::Post, "/b/main/purge/plan", R"({"before":"2026-01-01"})").body, "\"revisions\":0"));
}

TEST_P(RoutesTest, APurgeByCountIsAJobThatRemovesTheOldRevisions) {
    this->open();
    xnote::storage::Record record = this->page("a", "v0");

    for (int i = 1; i < 12; ++i)
        record = this->rewrite(record, "v" + std::to_string(i));
    (void)this->page("b", "other");
    this->settle();
    const xnote::server::Response started = this->call(Method::Post, "/b/main/purge", R"({"author":"Ada example","keep":2})");

    ASSERT_EQ(started.status, 202) << started.body;
    EXPECT_TRUE(has(started.body, "\"kind\":\"purge\""));
    EXPECT_TRUE(has(started.body, "\"state\":\"running\""));
    const std::string done = this->endOfPurge();

    ASSERT_TRUE(has(done, "\"state\":\"done\"")) << done;
    EXPECT_TRUE(has(done, "\"revisions\":10,\"records\":0,\"blobs\":0,\"backup\":false"));
    EXPECT_TRUE(has(done, "\"progress\":100"));
    const std::string history = this->call(Method::Get, "/b/main/pages/a/history").body;

    EXPECT_TRUE(has(history, "\"rev\":12"));
    EXPECT_TRUE(has(history, "\"rev\":11"));
    EXPECT_FALSE(has(history, "\"rev\":10"));
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/pages/a").body, "\"rev\":12")); // the record is as it was
    ASSERT_FALSE(this->_events.empty());
    EXPECT_TRUE(has(this->_events.back(), "job {\"id\":\"purge-1\",\"kind\":\"purge\",\"base\":\"main\",\"state\":\"done\",\"progress\":100,\"stage\":\"save\""));
    EXPECT_TRUE(has(this->_events.front(), "\"state\":\"running\""));
}

TEST_P(RoutesTest, APurgeShrinksTheFileAfterTheVacuum) {
    this->open();
    const std::string big(100000, 'x');
    xnote::storage::Record record = this->page("a", "v0", big);

    for (int i = 1; i < 40; ++i)
        record = this->rewrite(record, "v" + std::to_string(i), big + std::to_string(i));
    this->settle();
    const std::string done = (this->call(Method::Post, "/b/main/purge", R"({"keep":1})").status == 202) ? this->endOfPurge() : "refused";
    const std::size_t at = done.find("\"size\":{\"before\":");

    ASSERT_TRUE(has(done, "\"state\":\"done\"")) << done;
    ASSERT_NE(at, std::string::npos);
    const unsigned long long before = std::stoull(done.substr(at + 17));
    const unsigned long long after = std::stoull(done.substr(done.find("\"after\":", at) + 8));

    std::cout << "[purge] " << (GetParam() ? "sealed" : "open") << " base: " << before << " -> " << after << " bytes" << std::endl;
    EXPECT_GT(before, 2500000u);
    if (GetParam()) EXPECT_LE(after, 2u * 1048576u + 4096u); // a sealed base never gets under its two regions of 1 MiB (the Padme floor)
    else EXPECT_LT(after, before / 4);
    EXPECT_LT(after, before);
}

TEST_P(RoutesTest, APurgeOfTheTrashErasesTheDeletedRecordsAndTheirHistory) {
    this->open();
    xnote::storage::Record gone = this->page("gone", "Gone");
    const xnote::storage::Record kept = this->page("kept", "Kept");

    gone = this->rewrite(gone, "Gone twice");
    (void)this->_store->remove("pages", "gone", gone.rev, this->_me);
    (void)kept;
    this->settle();
    const std::string plan = this->call(Method::Post, "/b/main/purge/plan", R"({"keep":1,"trash":true})").body;

    EXPECT_TRUE(has(plan, "\"records\":1"));
    ASSERT_EQ(this->call(Method::Post, "/b/main/purge", R"({"keep":1,"trash":true})").status, 202);
    const std::string done = this->endOfPurge();

    ASSERT_TRUE(has(done, "\"state\":\"done\"")) << done;
    EXPECT_TRUE(has(done, "\"records\":1"));
    EXPECT_EQ(this->call(Method::Get, "/b/main/pages/gone/history").status, 404);
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/trash").body, "\"data\":[]"));
    EXPECT_EQ(this->call(Method::Get, "/b/main/pages/kept").status, 200);
}

TEST_P(RoutesTest, APurgeWithoutTheTrashStillLetsADeletedRecordBeRestored) {
    this->open();
    xnote::storage::Record record = this->page("a", "One");

    for (int i = 0; i < 5; ++i)
        record = this->rewrite(record, "v" + std::to_string(i));
    (void)this->_store->remove("pages", "a", record.rev, this->_me);
    this->settle();
    ASSERT_EQ(this->call(Method::Post, "/b/main/purge", R"({"keep":1})").status, 202);
    ASSERT_TRUE(has(this->endOfPurge(), "\"state\":\"done\""));
    EXPECT_EQ(this->call(Method::Get, "/b/main/pages/a/history").status, 200);
    const xnote::server::Response restored = this->call(Method::Post, "/b/main/pages/a/revert", "{}", "7");

    ASSERT_EQ(restored.status, 200) << restored.body;
    EXPECT_TRUE(has(restored.body, "\"title\":\"v4\""));
}

TEST_P(RoutesTest, ThePurgeBackupOptionRemovesTheCopyBeforeTheLastMigration) {
    this->open();
    (void)this->page("a", "One");
    if (!GetParam()) {
        std::ofstream(this->_temp->getFolder() / "base.prev") << "old copy";
        this->settle();
        EXPECT_TRUE(has(this->call(Method::Post, "/b/main/purge/plan", R"({"keep":1})").body, "\"backup\":true"));
    } else {
        std::ofstream(this->_temp->getFolder() / "base.prev") << "old copy"; // a sealed base keeps it as encrypted bytes: any bytes will do here
    }
    ASSERT_EQ(this->call(Method::Post, "/b/main/purge", R"({"keep":1,"backup":true})").status, 202);
    EXPECT_TRUE(has(this->endOfPurge(), "\"backup\":false"));
    EXPECT_FALSE(std::filesystem::exists(this->_temp->getFolder() / "base.prev"));
}

TEST_P(RoutesTest, ABadPurgeBodyIsRefused) {
    this->open();
    for (const char* body: {"{}", R"({"keep":1,"before":"2026-01-01"})", R"({"keep":0})", R"({"keep":100001})", R"({"keep":"3"})", R"({"before":"yesterday"})", R"({"before":"2026-13-01"})",
        R"({"keep":1,"kinds":"pages"})", R"({"keep":1,"kinds":["Bad"]})", R"({"keep":1,"trash":1})", R"({"keep":1,"extra":true})", R"([1])", ""}) {
        EXPECT_EQ(this->call(Method::Post, "/b/main/purge/plan", body).status, 400) << body;
        EXPECT_EQ(this->call(Method::Post, "/b/main/purge", body).status, 400) << body;
    }
    EXPECT_EQ(this->call(Method::Post, "/b/main/purge", R"({"before":"2026-11-01T00:00:00.000Z","kinds":["pages","tasks"]})").status, 202);
    (void)this->endOfPurge();
}

TEST_P(RoutesTest, OnePurgeRunsAtATimePerBase) {
    this->open();
    (void)this->page("a", "One");
    std::promise<void> release;
    std::shared_future<void> gate = release.get_future().share();
    std::future<void> hold = this->_worker->submit([gate](xnote::storage::Repository&) {gate.wait();}); // the worker is busy: the job waits behind it

    ASSERT_EQ(this->call(Method::Post, "/b/main/purge", R"({"keep":1})").status, 202);
    const xnote::server::Response busy = this->call(Method::Post, "/b/main/purge", R"({"keep":1})");

    EXPECT_EQ(busy.status, 409);
    EXPECT_TRUE(has(busy.body, "storage.purge_busy"));
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/purge").body, "\"state\":\"running\""));
    release.set_value();
    hold.get();
    EXPECT_TRUE(has(this->endOfPurge(), "\"state\":\"done\""));
    EXPECT_EQ(this->call(Method::Post, "/b/main/purge", R"({"keep":1})").status, 202); // the next one starts
    (void)this->endOfPurge();
}

TEST_P(RoutesTest, TheBlobStageCallsTheSweepOfTheBlobStore) {
    this->open();
    (void)this->page("a", "One");
    this->_history->setSweep([](const std::string& base) {return base == "main" ? std::uint64_t(3) : std::uint64_t(0);});
    ASSERT_EQ(this->call(Method::Post, "/b/main/purge", R"({"keep":1})").status, 202);
    EXPECT_TRUE(has(this->endOfPurge(), "\"blobs\":3"));
}

TEST_P(RoutesTest, TheLastPurgeIsNullBeforeAnyAndAnUnknownBaseIs404) {
    this->open();
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/purge").body, "\"data\":null"));
    EXPECT_EQ(this->call(Method::Get, "/b/other/purge").status, 404);
}
