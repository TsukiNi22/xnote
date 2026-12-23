/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 07/12/2026 by @author Tsukini

File Name:
##  @file Routes.cpp

File Description:
##  Search routes on an Open and a sealed base: answers, cursor, errors, status, rebuild job, no word in clear on disk
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/SealedTest.hpp"
#include "xnote/api/routes/SearchRoutes.hpp"
#include "xnote/core/base/BaseStore.hpp"
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/storage/TempBase.hpp"
#include "xnote/storage/Schema.hpp"
#include "xnote/server/Router.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/storage/Sql.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/api/Api.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <filesystem>
#include <iterator>
#include <fstream>
#include <thread>
#include <chrono>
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

// The base of the test: Open (false) or sealed (true), in Notebook mode
class SearchRoutesTest: public ::testing::TestWithParam<bool> {
    protected:
        std::unique_ptr<tests::storage::TempBase> _temp;
        std::unique_ptr<xnote::storage::BaseWorker> _worker;
        std::unique_ptr<xnote::core::BaseStore> _store;
        xnote::server::Router _router;
        xnote::api::Api _api;
        std::unique_ptr<xnote::api::SearchRoutes> _search;
        std::vector<std::string> _events;
        xnote::storage::Author _me = {"Ada example", false};

        void open(const bool readOnly = false)
        {
            xnote::api::BaseInfo info;

            this->_temp = std::make_unique<tests::storage::TempBase>(true);
            if (GetParam()) {
                this->_worker = xnote::storage::BaseWorker::createSealed(this->_temp->getFolder(), tests::sealed::spec(), tests::sealed::secret(tests::sealed::REAL), nullptr);
                info.kind = "sealed";
            } else {
                xnote::storage::Base::create(this->_temp->getFolder(), xnote::storage::Mode::Notebook, "Notes example");
                this->_worker = std::make_unique<xnote::storage::BaseWorker>(this->_temp->getFolder());
            }
            this->_store = std::make_unique<xnote::core::BaseStore>(*this->_worker);
            info.id = "main";
            info.name = "Notes example";
            info.mode = "notebook";
            info.readOnly = readOnly;
            this->_search = std::make_unique<xnote::api::SearchRoutes>(this->_api);
            this->_search->setPublisher([this](const std::string_view type, const std::string_view json) {this->_events.push_back(std::string(type) + " " + std::string(json));});
            this->_api.install(this->_router);
            this->_search->install(this->_router);
            this->_api.addBase(info, *this->_store);
        }

        void TearDown(void) override
        {
            if (this->_search) this->_search->end();
            this->_search.reset();
            this->_store.reset();
            this->_worker.reset();
        }

        xnote::server::Response call(const Method method, const std::string& target, const std::string& body = "")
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
            return this->_router.dispatch(request);
        }

        void page(const std::string& id, const std::string& title, const std::string& body = "") {(void)this->_store->create("pages", id, "{\"title\":\"" + title + "\",\"body\":\"" + body + "\",\"lang\":\"en\"}", this->_me);};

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

        // The status once the last rebuild ended
        std::string endOfRebuild(void)
        {
            for (int i = 0; i < 400; ++i) {
                const std::string body = this->call(Method::Get, "/b/main/search/status").body;

                if (has(body, "\"state\":\"done\"") || has(body, "\"state\":\"failed\"")) return body;
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            return "no end";
        }
};

}

INSTANTIATE_TEST_SUITE_P(Bases, SearchRoutesTest, ::testing::Bool(), [](const ::testing::TestParamInfo<bool>& info) {return info.param ? std::string("Sealed") : std::string("Open");});

/* ------------------------------- search ------------------------------- */

TEST_P(SearchRoutesTest, TheSearchAnswers) {
    this->open();
    this->page("p1", "Sensor calibration", "How to calibrate the pressure sensor of the buoy.");
    this->page("p2", "Bread", "flour water salt");
    const xnote::server::Response response = this->call(Method::Get, "/b/main/search?q=sensor");

    ASSERT_EQ(response.status, 200) << response.body;
    EXPECT_TRUE(has(response.body, "\"query\":{\"words\":[\"sensor\"],\"tags\":[],\"kinds\":[],\"lang\":\"en\",\"partial\":true}"));
    EXPECT_TRUE(has(response.body, "\"kind\":\"pages\",\"id\":\"p1\""));
    EXPECT_TRUE(has(response.body, "\"tier\":\"prefix\""));
    EXPECT_TRUE(has(response.body, "\"title\":{\"field\":\"title\",\"text\":\"Sensor calibration\",\"ranges\":[[0,6]],\"cut\":[false,false]}"));
    EXPECT_TRUE(has(response.body, "\"total\":1"));
    EXPECT_TRUE(has(response.body, "\"index\":{\"state\":\"ready\",\"pending\":0,\"progress\":100}"));
    EXPECT_TRUE(has(response.body, "\"next\":null"));
    EXPECT_FALSE(has(response.body, "\"id\":\"p2\""));
}

// 5.Z: the state after migration 3 on a base with records: the worker fills the index between the requests, then saves a sealed base
TEST_P(SearchRoutesTest, TheIndexFillsInTheBackground) {
    this->open();
    for (int i = 0; i < 450; ++i)
        this->page("k" + std::to_string(i), "Kestrel " + std::to_string(i));
    xnote::storage::BaseWorker* worker = this->_worker.get();
    const std::chrono::steady_clock::time_point limit = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    std::string body;

    worker->submitBase([](xnote::storage::Base& base) {xnote::storage::sql::exec(base.getHandle(), std::string(xnote::storage::Schema::getMigrations()[2]));}).get();
    do {
        const xnote::server::Response status = this->call(Method::Get, "/b/main/search/status");

        ASSERT_EQ(status.status, 200) << status.body;
        body = status.body;
        EXPECT_TRUE(has(body, "\"progress\":")) << body;
        if (has(body, "\"state\":\"building\"")) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    } while (has(body, "\"state\":\"building\"") && std::chrono::steady_clock::now() < limit);
    EXPECT_TRUE(has(body, "\"state\":\"ready\"")) << body;
    const xnote::server::Response found = this->call(Method::Get, "/b/main/search?q=kestrel&limit=1");

    EXPECT_TRUE(has(found.body, "\"total\":450")) << found.body;
    EXPECT_TRUE(has(found.body, "\"index\":{\"state\":\"ready\",\"pending\":0,\"progress\":100}"));
    this->settle(); // a sealed base saved the filled index
}

TEST_P(SearchRoutesTest, TheCursorPages) {
    this->open();
    for (int i = 0; i < 25; ++i)
        this->page("p" + std::to_string(i), "Heron " + std::to_string(i));
    const xnote::server::Response first = this->call(Method::Get, "/b/main/search?q=heron&limit=10");
    const std::size_t at = first.body.find("\"next\":\"");

    ASSERT_EQ(first.status, 200) << first.body;
    ASSERT_NE(at, std::string::npos) << first.body;
    const std::string cursor = first.body.substr(at + 8, first.body.find('"', at + 8) - at - 8);
    const xnote::server::Response second = this->call(Method::Get, "/b/main/search?q=heron&limit=10&cursor=" + cursor);
    EXPECT_EQ(second.status, 200) << second.body;
    EXPECT_TRUE(has(second.body, "\"total\":25"));
    EXPECT_EQ(this->call(Method::Get, "/b/main/search?q=other&limit=10&cursor=" + cursor).status, 400); // another query
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/search?q=heron&cursor=nope").body, "search.invalid_cursor"));
}

TEST_P(SearchRoutesTest, GroupsByKind) {
    this->open();
    this->page("p1", "Heron");
    (void)this->_store->create("tasks", "t1", "{\"title\":\"Watch the heron\",\"lang\":\"en\"}", this->_me);
    const xnote::server::Response response = this->call(Method::Get, "/b/main/search?q=heron&group=kind");

    ASSERT_EQ(response.status, 200) << response.body;
    EXPECT_TRUE(has(response.body, "\"groups\":[{\"kind\":\"pages\",\"count\":1"));
    EXPECT_TRUE(has(response.body, "{\"kind\":\"tasks\",\"count\":1"));
    EXPECT_TRUE(has(response.body, "\"results\":[],\"groups\""));
}

TEST_P(SearchRoutesTest, TheErrors) {
    this->open();
    const xnote::server::Response invalid = this->call(Method::Get, "/b/main/search?q=" + std::string(300, 'a'));

    EXPECT_EQ(invalid.status, 400);
    EXPECT_TRUE(has(invalid.body, "search.invalid_query"));
    EXPECT_FALSE(has(invalid.body, "aaaaaaaa"));
    EXPECT_EQ(this->call(Method::Get, "/b/main/search?q=a&lang=ENG").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/search?q=a&limit=x").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/search?q=a&group=day").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/search?q=a&kinds=Bad-Kind").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/other/search?q=a").status, 404);
    EXPECT_EQ(this->call(Method::Post, "/b/main/search/rebuild", "[1]").status, 400);
}

/* ------------------------------- status / rebuild ------------------------------- */

TEST_P(SearchRoutesTest, TheRebuildJob) {
    this->open();
    this->page("p1", "Heron");
    this->page("p2", "Kestrel");
    const xnote::server::Response started = this->call(Method::Post, "/b/main/search/rebuild");

    ASSERT_EQ(started.status, 202) << started.body;
    EXPECT_TRUE(has(started.body, "\"kind\":\"search.rebuild\""));
    const std::string status = this->endOfRebuild();
    EXPECT_TRUE(has(status, "\"state\":\"done\"")) << status;
    EXPECT_TRUE(has(status, "\"result\":{\"records\":2,")) << status;
    EXPECT_TRUE(has(status, "{\"state\":\"ready\",\"version\":1,\"records\":2,\"rows\":2,")) << status;
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/search?q=kestrel").body, "\"id\":\"p2\""));
    EXPECT_FALSE(this->_events.empty());
    EXPECT_TRUE(has(this->_events.back(), "\"kind\":\"search.rebuild\""));
}

TEST_P(SearchRoutesTest, ReadOnlyCannotRebuild) {
    this->open(true);
    EXPECT_EQ(this->call(Method::Post, "/b/main/search/rebuild").status, 403);
    EXPECT_EQ(this->call(Method::Get, "/b/main/search?q=a").status, 200);
}

/* ------------------------------- sealed ------------------------------- */

TEST_P(SearchRoutesTest, NoIndexedWordInClearOnDisk) {
    const std::string marker = "zebracornmarker";

    this->open();
    this->page("p1", "Note " + marker, marker + " in the body too");
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/search?q=" + marker).body, "\"id\":\"p1\""));
    this->settle();
    if (!GetParam()) return; // an Open base is plain SQLite by design
    for (const std::filesystem::directory_entry& entry: std::filesystem::directory_iterator(this->_temp->getFolder())) {
        std::ifstream file(entry.path(), std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

        EXPECT_EQ(bytes.find("zebracorn"), std::string::npos) << entry.path().filename();
        EXPECT_EQ(bytes.find("rnmar"), std::string::npos) << entry.path().filename(); // no trigram run of the vocabulary either
    }
}
