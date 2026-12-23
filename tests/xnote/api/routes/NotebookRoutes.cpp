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
##  @file NotebookRoutes.cpp

File Description:
##  Unit tests of the Notebook routes over a real base: calendar range, task and journal filters, template use, backlinks, content settings
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/RepositoryRecords.hpp"
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/notebook/Notebook.hpp"
#include "xnote/notebook/demo/Starter.hpp"
#include "xnote/server/Router.hpp"
#include "xnote/core/base/BaseStore.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/api/Api.hpp"
#include "tools/TempDir.hpp"
#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <vector>

using xnote::server::Method;
using xnote::server::Response;

namespace {

class NotebookRoutesTest: public ::testing::Test {
    protected:
        tests::tools::TempDir _dir;
        std::unique_ptr<xnote::storage::BaseWorker> _worker;
        std::unique_ptr<xnote::core::BaseStore> _store;
        xnote::server::Router _router;
        xnote::api::Api _api;

        void open(const bool readOnly = false)
        {
            xnote::api::BaseInfo info;

            xnote::storage::Base::create(this->_dir / "base", xnote::storage::Mode::Notebook, "Test");
            this->_worker = std::make_unique<xnote::storage::BaseWorker>(this->_dir / "base");
            this->_store = std::make_unique<xnote::core::BaseStore>(*this->_worker);
            (void)this->_worker->submit([](xnote::storage::Repository& repository) {
                xnote::notebook::RepositoryRecords records(repository);
                xnote::notebook::Notebook notebook(records);

                xnote::notebook::Starter::seed(notebook);
                return 0;
            }).get();
            info.id = "main";
            info.name = "Test";
            info.mode = "notebook";
            info.readOnly = readOnly;
            this->_api.install(this->_router);
            this->_api.addBase(info, *this->_store);
        }

        void TearDown(void) override
        {
            this->_store.reset();
            this->_worker.reset();
        }

        Response call(const Method method, const std::string& target, const std::string& body = "", const std::vector<std::pair<std::string, std::string>>& headers = {})
        {
            xnote::server::Request request;
            const std::size_t mark = target.find('?');

            request.method = method;
            request.path = target.substr(0, mark);
            if (mark != std::string::npos) {
                std::size_t from = mark + 1;

                while (from < target.size()) {
                    const std::size_t to = target.find('&', from);
                    const std::string pair = target.substr(from, to == std::string::npos ? std::string::npos : to - from);
                    const std::size_t eq = pair.find('=');

                    request.query[pair.substr(0, eq)] = eq == std::string::npos ? "" : pair.substr(eq + 1);
                    if (to == std::string::npos) break;
                    from = to + 1;
                }
            }
            request.body = body;
            for (const auto &[name, value]: headers) request.headers[name] = value;
            return this->_router.dispatch(request);
        }

        Response add(const std::string& kind, const std::string& data, const std::string& id = "")
        {
            return this->call(Method::Post, "/api/v1/b/main/" + kind, "{\"author\":\"Ines\",\"data\":" + data + (id.empty() ? "" : ",\"id\":\"" + id + "\"") + "}");
        }
};

bool has(const Response& response, const std::string& text)
{
    return response.body.find(text) != std::string::npos;
}

std::size_t count(const Response& response, const std::string& text)
{
    std::size_t n = 0;

    for (std::size_t at = response.body.find(text); at != std::string::npos; at = response.body.find(text, at + 1)) n++;
    return n;
}

} // namespace

/* ------------------------------- the kinds over HTTP ------------------------------- */

TEST_F(NotebookRoutesTest, KindsAreValidatedOnWrite) {
    this->open();

    EXPECT_EQ(this->add("tasks", R"({"title":"Seeds","due":"2027-01-08"})").status, 201);
    EXPECT_EQ(this->add("tasks", R"({"title":"Seeds","due":"2027-02-30"})").status, 400);
    EXPECT_TRUE(has(this->add("calendar", R"({"title":"x","date":"2026-12-04","time":"25:00"})"), "notebook.invalid"));
    EXPECT_EQ(this->add("bookmarks", R"j({"url":"javascript:alert(1)"})j").status, 400);
    EXPECT_EQ(this->add("snippets", R"({"title":"S","syntax":"js","code":"x"})").status, 201);
    EXPECT_EQ(this->add("journal", R"({"date":"2026-12-04","body":"x"})").status, 201);
    EXPECT_TRUE(has(this->call(Method::Get, "/api/v1/b/main/journal/2026-12-04"), "\"id\":\"2026-12-04\""));
    EXPECT_EQ(this->add("journal", R"({"date":"2026-12-04","body":"again"})").status, 409);
    EXPECT_EQ(this->add("journal", R"({"date":"2026-12-05"})", "other").status, 400);
}

/* ------------------------------- calendar range ------------------------------- */

TEST_F(NotebookRoutesTest, CalendarRangeAcrossYears) {
    this->open();
    (void)this->add("calendar", R"({"title":"Holiday","date":"2026-12-28","end":"2027-01-03"})", "holiday");
    (void)this->add("calendar", R"({"title":"Trip","date":"2027-02-12"})", "trip");
    (void)this->add("tasks", R"({"title":"Seeds","due":"2027-01-08"})", "seeds");
    (void)this->add("journal", R"({"date":"2026-12-31","body":"secret body","mood":3})");

    const Response range = this->call(Method::Get, "/api/v1/b/main/calendar?from=2026-12-15&to=2027-01-31");

    EXPECT_EQ(range.status, 200) << range.body;
    EXPECT_TRUE(has(range, "\"id\":\"holiday\""));
    EXPECT_FALSE(has(range, "\"id\":\"trip\""));
    EXPECT_TRUE(has(range, "\"id\":\"seeds\""));
    EXPECT_TRUE(has(range, "\"mood\":3"));
    EXPECT_FALSE(has(range, "secret body")) << "the journal of a range carries no body";
    EXPECT_TRUE(has(range, "\"truncated\":false"));
    const Response only = this->call(Method::Get, "/api/v1/b/main/calendar?from=2026-12-15&to=2027-01-31&show=events");

    EXPECT_FALSE(has(only, "\"id\":\"seeds\""));
}

TEST_F(NotebookRoutesTest, CalendarRangeRefusals) {
    this->open();

    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/calendar?from=2026-12-15").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/calendar?from=2026-12-15&to=2026-12-01").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/calendar?from=nope&to=2026-12-01").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/calendar?from=2026-01-01&to=2027-01-02").status, 400); // notebook.limit: 367 days
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/calendar?from=2026-12-01&to=2026-12-31&show=moons").status, 400);
}

TEST_F(NotebookRoutesTest, PlainListsStayTheGenericOnes) {
    this->open();
    (void)this->add("calendar", R"({"title":"E","date":"2026-12-04"})", "e");
    const Response list = this->call(Method::Get, "/api/v1/b/main/calendar");

    EXPECT_EQ(list.status, 200);
    EXPECT_TRUE(has(list, "\"id\":\"e\""));
    EXPECT_TRUE(has(list, "\"next\":null"));
}

/* ------------------------------- task and journal filters ------------------------------- */

TEST_F(NotebookRoutesTest, TaskFilterAndPages) {
    this->open();
    (void)this->add("tasks", R"({"title":"Late","due":"2026-12-01"})", "a");
    (void)this->add("tasks", R"({"title":"Today","due":"2026-12-04"})", "b");
    (void)this->add("tasks", R"({"title":"Done","done":true})", "c");
    (void)this->add("tasks", R"({"title":"Never"})", "d");

    const Response open = this->call(Method::Get, "/api/v1/b/main/tasks?state=overdue,today&today=2026-12-04");

    EXPECT_EQ(open.status, 200) << open.body;
    EXPECT_EQ(count(open, "\"title\""), 2u);
    EXPECT_TRUE(has(open, "\"total\":2"));
    const Response page = this->call(Method::Get, "/api/v1/b/main/tasks?state=open&today=2026-12-04&limit=2");

    EXPECT_TRUE(has(page, "\"total\":3"));
    EXPECT_TRUE(has(page, "\"next\":\"2\""));
    EXPECT_FALSE(has(this->call(Method::Get, "/api/v1/b/main/tasks?state=open&today=2026-12-04&limit=2&cursor=2"), "\"next\":\"")); // the last page
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/tasks?state=whenever").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/tasks?sort=luck").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/tasks?state=open&cursor=x").status, 400);
}

TEST_F(NotebookRoutesTest, JournalFilter) {
    this->open();
    (void)this->add("journal", R"({"date":"2026-12-03","mood":2})");
    (void)this->add("journal", R"({"date":"2026-12-04","mood":4,"tags":["ops"]})");

    const Response newest = this->call(Method::Get, "/api/v1/b/main/journal?order=desc");

    EXPECT_LT(newest.body.find("2026-12-04"), newest.body.find("2026-12-03"));
    EXPECT_TRUE(has(this->call(Method::Get, "/api/v1/b/main/journal?tag=ops"), "\"total\":1"));
    EXPECT_TRUE(has(this->call(Method::Get, "/api/v1/b/main/journal?mood=2"), "\"total\":1"));
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/journal?order=sideways").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/journal?mood=9").status, 400);
}

/* ------------------------------- templates ------------------------------- */

TEST_F(NotebookRoutesTest, TemplateUse) {
    this->open();
    const Response page = this->call(Method::Post, "/api/v1/b/main/templates/meeting/use", R"({"author":"Ines","title":"Kickoff","date":"2026-12-04"})");

    EXPECT_EQ(page.status, 201) << page.body;
    EXPECT_TRUE(has(page, "\"id\":\"kickoff\""));
    EXPECT_TRUE(has(page, "# Kickoff"));
    EXPECT_TRUE(has(page, "\"authors\":[\"Ines\"]"));
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/templates/meeting/use", R"({"author":"Ines","title":" "})").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/templates/ghost/use", R"({"title":"x"})").status, 404);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/templates/meeting/use", R"({"title":"x","into":"journal"})").status, 400);
}

TEST_F(NotebookRoutesTest, TemplateUseOnTheJournal) {
    this->open();
    const std::string body = R"({"author":"Ines","into":"journal","date":"2026-12-04","today":"2026-12-04"})";
    const Response first = this->call(Method::Post, "/api/v1/b/main/templates/daily/use", body);

    EXPECT_EQ(first.status, 201) << first.body;
    const Response clash = this->call(Method::Post, "/api/v1/b/main/templates/daily/use", body);

    EXPECT_EQ(clash.status, 409);
    EXPECT_TRUE(has(clash, "\"rev\":1"));
    const Response append = this->call(Method::Post, "/api/v1/b/main/templates/daily/use", body, {{"if-match", "1"}});

    EXPECT_EQ(append.status, 200) << append.body;
    EXPECT_TRUE(has(append, "\"rev\":2"));
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/templates/daily/use", body, {{"if-match", "1"}}).status, 409); // stale
}

TEST_F(NotebookRoutesTest, DryRunNeedsNoWrite) {
    this->open(true);
    const Response dry = this->call(Method::Post, "/api/v1/b/main/templates/blank/use", R"({"title":"Plan","dryRun":true})");

    EXPECT_EQ(dry.status, 200) << dry.body;
    EXPECT_TRUE(has(dry, "# Plan"));
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/templates/blank/use", R"({"title":"Plan"})").status, 403);
    EXPECT_FALSE(this->_store->get("pages", "plan").has_value());
}

/* ------------------------------- backlinks ------------------------------- */

TEST_F(NotebookRoutesTest, Backlinks) {
    this->open();
    (void)this->add("pages", R"({"title":"Garden plan"})", "garden");
    (void)this->add("tasks", R"({"title":"Seeds","page":"Garden plan"})", "t1");
    (void)this->add("journal", R"({"date":"2026-12-04","body":"[[Garden plan]]","tasks":["t1"]})");

    const Response pages = this->call(Method::Get, "/api/v1/b/main/pages/garden/backlinks");

    EXPECT_EQ(pages.status, 200) << pages.body;
    EXPECT_TRUE(has(pages, "{\"kind\":\"journal\",\"id\":\"2026-12-04\",\"edge\":\"link\""));
    EXPECT_TRUE(has(pages, "{\"kind\":\"tasks\",\"id\":\"t1\",\"edge\":\"link\",\"title\":\"Seeds\""));
    EXPECT_TRUE(has(this->call(Method::Get, "/api/v1/b/main/tasks/t1/backlinks"), "\"edge\":\"mention\""));
    EXPECT_TRUE(has(this->call(Method::Get, "/api/v1/b/main/pages/nothing-yet/backlinks"), "\"data\":[]"));
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/entities/x/backlinks").status, 400);
}

/* ------------------------------- content settings ------------------------------- */

TEST_F(NotebookRoutesTest, ContentSettings) {
    this->open();
    const Response first = this->call(Method::Get, "/api/v1/b/main/settings/content");

    EXPECT_EQ(first.status, 200) << first.body;
    EXPECT_TRUE(has(first, "\"rev\":0"));
    EXPECT_TRUE(has(first, "\"name\":\"Anonymous\""));
    const std::string patch = R"({"author":"Ines","data":{"content":{"langs":["fr","en"],"defaultLang":"fr"},"author":{"name":"Ines"}}})";

    EXPECT_EQ(this->call(Method::Put, "/api/v1/b/main/settings/content", patch).status, 428);
    const Response saved = this->call(Method::Put, "/api/v1/b/main/settings/content", patch, {{"if-match", "0"}});

    EXPECT_EQ(saved.status, 200) << saved.body;
    EXPECT_TRUE(has(saved, "\"rev\":1"));
    EXPECT_TRUE(has(saved, "\"known\":[\"Ines\"]"));
    const Response stale = this->call(Method::Put, "/api/v1/b/main/settings/content", patch, {{"if-match", "0"}});

    EXPECT_EQ(stale.status, 409);
    EXPECT_TRUE(has(stale, "\"rev\":1"));
    EXPECT_EQ(this->call(Method::Put, "/api/v1/b/main/settings/content", R"({"data":{"content":{"defaultLang":"de"}}})", {{"if-match", "1"}}).status, 400);
    // a record without a language now follows the author language
    EXPECT_TRUE(has(this->add("tasks", R"({"title":"x"})"), "\"lang\":\"fr\""));
}

TEST_F(NotebookRoutesTest, ContentSettingsReadOnly) {
    this->open(true);

    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/settings/content").status, 200);
    EXPECT_EQ(this->call(Method::Put, "/api/v1/b/main/settings/content", R"({"data":{}})", {{"if-match", "0"}}).status, 403);
}
