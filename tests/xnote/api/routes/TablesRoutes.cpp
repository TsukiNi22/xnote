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
##  @file TablesRoutes.cpp
File Description:
##  Tests of the graph, history, revert, restore, trash and purge routes on a real Open base and a real sealed base
\**************************************************************/
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/SealedTest.hpp"
#include "xnote/api/routes/TablesRoutes.hpp"
#include "xnote/core/base/BaseStore.hpp"
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/storage/TempBase.hpp"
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
class TablesRoutesTest: public ::testing::TestWithParam<bool> {
    protected:
        std::unique_ptr<tests::storage::TempBase> _temp;
        std::unique_ptr<xnote::storage::BaseWorker> _worker;
        std::unique_ptr<xnote::core::BaseStore> _store;
        xnote::server::Router _router;
        xnote::api::Api _api;
        std::unique_ptr<xnote::api::TablesRoutes> _tables;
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
            this->_tables = std::make_unique<xnote::api::TablesRoutes>(this->_api);
            this->_tables->setPublisher([this](const std::string_view type, const std::string_view json) {this->_events.push_back(std::string(type) + " " + std::string(json));});
            this->_api.install(this->_router);
            this->_tables->install(this->_router);
            this->_api.addBase(info, *this->_store);
        }

        void TearDown(void) override
        {
            this->_tables.reset();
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

        void table(void)
        {
            (void)this->_store->create("tables", "items", R"({"name":"Items","columns":[{"id":"name","name":"Name","type":"text"},{"id":"status","name":"Status","type":"select","options":["Idea","Done"]},{"id":"budget","name":"Budget","type":"number"}],"views":[{"id":"all","name":"All","type":"table","filters":[],"sorts":[]}]})", this->_me);
            (void)this->_store->create("rows", "items.a", R"({"table":"items","cells":{"name":"Alpha","status":"Done","budget":30}})", this->_me);
            (void)this->_store->create("rows", "items.b", R"({"table":"items","cells":{"name":"Beta","status":"Idea","budget":10}})", this->_me);
            (void)this->_store->create("rows", "items.c", R"({"table":"items","cells":{"name":"Gamma","status":"Done","budget":20}})", this->_me);
        }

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
};

}

INSTANTIATE_TEST_SUITE_P(Bases, TablesRoutesTest, ::testing::Bool(), [](const ::testing::TestParamInfo<bool>& info) {return info.param ? std::string("Sealed") : std::string("Open");});

TEST_P(TablesRoutesTest, TheRowsAreFilteredSortedAndSummed) {
    this->open();
    this->table();
    const xnote::server::Response all = this->call(Method::Get, "/b/main/tables/items/rows");
    const xnote::server::Response done = this->call(Method::Get, "/b/main/tables/items/rows?filter=status:is:Done&sort=budget:desc&sum=budget:sum");
    const xnote::server::Response two = this->call(Method::Get, "/b/main/tables/items/rows?filter=status:is:Done&filter2=budget:gt:25");
    const xnote::server::Response paged = this->call(Method::Get, "/b/main/tables/items/rows?limit=2");
    const xnote::server::Response grouped = this->call(Method::Get, "/b/main/tables/items/rows?group=status");

    ASSERT_EQ(all.status, 200) << all.body;
    EXPECT_TRUE(has(all.body, "\"total\":3"));
    ASSERT_EQ(done.status, 200) << done.body;
    EXPECT_TRUE(has(done.body, "\"total\":2"));
    EXPECT_LT(done.body.find("items.a"), done.body.find("items.c"));
    EXPECT_TRUE(has(done.body, "\"summaries\":{\"budget\":50"));
    ASSERT_EQ(two.status, 200) << two.body;
    EXPECT_TRUE(has(two.body, "\"total\":1"));
    ASSERT_EQ(paged.status, 200) << paged.body;
    EXPECT_FALSE(has(paged.body, "\"next\":null"));
    ASSERT_EQ(grouped.status, 200) << grouped.body;
    EXPECT_TRUE(has(grouped.body, "\"groups\":[{\"key\":\"Idea\",\"count\":1},{\"key\":\"Done\",\"count\":2}"));
}

TEST_P(TablesRoutesTest, ABadQueryIsRefused) {
    this->open();
    this->table();

    EXPECT_EQ(this->call(Method::Get, "/b/main/tables/items/rows?filter=ghost:eq:x").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/tables/items/rows?limit=abc").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/tables/ghost/rows").status, 404);
}

TEST_P(TablesRoutesTest, ARetypeHasADryRunAndAnEvent) {
    this->open();
    this->table();
    const std::uint64_t rev = this->_store->get("tables", "items")->rev;
    const xnote::server::Response dry = this->call(Method::Post, "/b/main/tables/items/columns/budget/type", R"({"type":"text","dryRun":true})", std::to_string(rev));
    const xnote::server::Response real = this->call(Method::Post, "/b/main/tables/items/columns/budget/type", R"({"type":"text"})", std::to_string(rev));

    ASSERT_EQ(dry.status, 200) << dry.body;
    EXPECT_TRUE(has(dry.body, "\"samples\""));
    ASSERT_EQ(real.status, 200) << real.body;
    ASSERT_FALSE(this->_events.empty());
    EXPECT_TRUE(has(this->_events.back(), "table "));
    EXPECT_TRUE(has(this->_events.back(), "\"op\":\"type\""));
}

TEST_P(TablesRoutesTest, AStaleRevisionIsAConflict) {
    this->open();
    this->table();

    EXPECT_EQ(this->call(Method::Delete, "/b/main/tables/items/columns/budget", "", "999").status, 409);
    EXPECT_TRUE(this->_events.empty());
}

TEST_P(TablesRoutesTest, AColumnIsRemovedAndAnOptionRenamed) {
    this->open();
    this->table();
    const std::uint64_t rev = this->_store->get("tables", "items")->rev;
    const xnote::server::Response renamed = this->call(Method::Post, "/b/main/tables/items/columns/status/options", R"({"from":"Done","to":"Shipped"})", std::to_string(rev));

    ASSERT_EQ(renamed.status, 200) << renamed.body;
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/tables/items/rows?filter=status:is:Shipped").body, "\"total\":2"));
    const std::uint64_t next = this->_store->get("tables", "items")->rev;
    const xnote::server::Response removed = this->call(Method::Delete, "/b/main/tables/items/columns/budget", "", std::to_string(next));

    ASSERT_EQ(removed.status, 200) << removed.body;
    EXPECT_FALSE(has(this->call(Method::Get, "/b/main/tables/items/rows").body, "\"budget\""));
    EXPECT_TRUE(has(this->_events.back(), "\"op\":\"delete_column\""));
}

TEST_P(TablesRoutesTest, AReadOnlyBaseRefusesTheColumnRoutes) {
    this->open(true);
    this->table();
    const std::uint64_t rev = this->_store->get("tables", "items")->rev;

    EXPECT_EQ(this->call(Method::Delete, "/b/main/tables/items/columns/budget", "", std::to_string(rev)).status, 403);
    EXPECT_EQ(this->call(Method::Get, "/b/main/tables/items/rows").status, 200);
}

TEST_P(TablesRoutesTest, OnlyANotebookHasTables) {
    this->open(false, xnote::storage::Mode::Vault);

    EXPECT_NE(this->call(Method::Get, "/b/main/tables/items/rows").status, 200);
}
