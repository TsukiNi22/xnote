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
##  @file Api.cpp

File Description:
##  Unit tests of the generic record routes: lists, writes, revisions, errors, events (fake store, no socket)
\**************************************************************/

#include "xnote/server/ServerType.hpp"
#include "xnote/server/Router.hpp"
#include "xnote/api/Support.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/api/Api.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <utility>
#include <string>
#include <vector>

using xnote::server::Method;

/* ------------------------------- fixture ------------------------------- */

namespace {

class ApiTest: public ::testing::Test {
    protected:
        xnote::server::Router _router;
        xnote::api::Api _api;
        tests::api::FakeStore _store;
        std::vector<std::pair<std::string, std::string>> _events;

        void SetUp(void) override
        {
            xnote::api::BaseInfo info;

            info.id = "main";
            info.name = "Notes";
            info.mode = "notebook";
            this->_api.setPublisher([this](const std::string_view type, const std::string_view json) {this->_events.emplace_back(std::string(type), std::string(json));});
            this->_api.install(this->_router);
            this->_api.addBase(info, this->_store);
        }

        xnote::server::Response call(const Method method, const std::string& target, const std::string& body = "", const std::vector<std::pair<std::string, std::string>>& headers = {})
        {
            xnote::server::Request request;
            const std::size_t mark = target.find('?');

            request.method = method;
            request.path = target.substr(0, mark);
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
            for (const auto &[name, value]: headers)
                request.headers[name] = value;
            return this->_router.dispatch(request);
        }

        // creates a record and returns its id
        std::string add(const std::string& kind, const std::string& data, const std::string& id = "")
        {
            const std::string body = "{\"data\":" + data + (id.empty() ? "" : ",\"id\":\"" + id + "\"") + "}";
            const xnote::server::Response response = this->call(Method::Post, "/api/v1/b/main/" + kind, body);
            const std::size_t at = response.body.find("\"id\":\"") + 6;

            return response.body.substr(at, response.body.find('"', at) - at);
        }
};

bool has(const xnote::server::Response& response, const std::string& text)
{
    return response.body.find(text) != std::string::npos;
}

} // namespace

/* ------------------------------- session and bases ------------------------------- */

TEST_F(ApiTest, Session) {
    const xnote::server::Response response = this->call(Method::Get, "/api/v1/session");

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, "\"role\":\"owner\""));
}

TEST_F(ApiTest, Bases) {
    const xnote::server::Response response = this->call(Method::Get, "/api/v1/bases");

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, "\"id\":\"main\""));
}

TEST_F(ApiTest, UnknownBase) {
    const xnote::server::Response response = this->call(Method::Get, "/api/v1/b/other/pages");

    EXPECT_EQ(response.status, 404);
    EXPECT_TRUE(has(response, "api.base_not_found"));
}

TEST_F(ApiTest, LockedBase) {
    xnote::api::BaseInfo info;

    info.id = "vault";
    info.locked = true;
    this->_api.addBase(info, this->_store);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/vault/pages").status, 423);
    EXPECT_TRUE(has(this->call(Method::Get, "/api/v1/b/vault/pages"), "api.base_locked"));
}

TEST_F(ApiTest, ReadOnlyBaseReadsButRefusesWrites) {
    xnote::api::BaseInfo info;

    info.id = "ro";
    info.readOnly = true;
    this->_api.addBase(info, this->_store);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/ro/pages").status, 200);

    const xnote::server::Response response = this->call(Method::Post, "/api/v1/b/ro/pages", R"({"data":{}})");

    EXPECT_EQ(response.status, 403);
    EXPECT_TRUE(has(response, "storage.read_only"));
}

TEST_F(ApiTest, FindGivesAnUnlockedBaseOfTheRegistryAndNothingElse) {
    xnote::api::BaseInfo info;
    xnote::api::BaseInfo found;
    xnote::api::IRecordStore* store = nullptr;

    EXPECT_TRUE(this->_api.find("main", found, store));
    EXPECT_EQ(found.id, "main");
    EXPECT_NE(store, nullptr);
    EXPECT_FALSE(this->_api.find("nothing", found, store));
    info.id = "vault";
    info.locked = true;
    this->_api.addBase(info, this->_store);
    EXPECT_FALSE(this->_api.find("vault", found, store)); // locked: not shared
}

TEST_F(ApiTest, RemovedBaseIsGone) {
    this->_api.removeBase("main");
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/pages").status, 404);
}

/* ------------------------------- create and read ------------------------------- */

TEST_F(ApiTest, CreateWithoutIdLetsTheBasePick) {
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/b/main/pages", R"({"data":{"title":"T"}})");

    EXPECT_EQ(response.status, 201);
    EXPECT_TRUE(has(response, "\"id\":\"gen1\""));
    EXPECT_TRUE(has(response, "\"rev\":1"));
    EXPECT_TRUE(has(response, "\"title\":\"T\""));
}

TEST_F(ApiTest, CreateWithAnId) {
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/b/main/journal", R"({"id":"2026-12-04","data":{"text":"x"}})");

    EXPECT_EQ(response.status, 201);
    EXPECT_TRUE(has(response, "\"id\":\"2026-12-04\""));
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/journal/2026-12-04").status, 200);
}

TEST_F(ApiTest, CreateTakenIdIsAConflict) {
    (void)this->add("journal", "{}", "2026-12-04");
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/journal", R"({"id":"2026-12-04","data":{}})").status, 409);
}

TEST_F(ApiTest, CalendarKindIsServed) {
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/calendar", R"({"data":{"title":"Meeting"}})").status, 201);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/calendar").status, 200);
}

TEST_F(ApiTest, CreateRefusesBadInput) {
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/pages", R"({"data":{}, "id":"a:b"})").status, 400); // a colon in the id
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/pages", R"({"data":{}, "id":".hidden"})").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/pages", R"({"data":{}, "id":12})").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/pages", R"({"title":"no data"})").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/pages", R"({"data":[1]})").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/pages", "[1]").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/pages", "{not json").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/pages", "").status, 400);
}

TEST_F(ApiTest, InvalidKind) {
    const xnote::server::Response response = this->call(Method::Get, "/api/v1/b/main/Bad-Kind");

    EXPECT_EQ(response.status, 400);
    EXPECT_TRUE(has(response, "storage.invalid_kind"));
}

TEST_F(ApiTest, AuthorComesFromTheBody) {
    (void)this->call(Method::Post, "/api/v1/b/main/pages", R"({"author":"alice","data":{}})");
    EXPECT_EQ(this->_store.lastAuthor.name, "alice");
    EXPECT_FALSE(this->_store.lastAuthor.ai);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/main/pages", R"({"author":3,"data":{}})").status, 400);
}

TEST_F(ApiTest, GetMissingAndDeleted) {
    const xnote::server::Response missing = this->call(Method::Get, "/api/v1/b/main/pages/none");

    EXPECT_EQ(missing.status, 404);
    EXPECT_TRUE(has(missing, "storage.not_found"));
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/pages/bad:id").status, 400);

    const std::string id = this->add("pages", "{}");

    EXPECT_EQ(this->call(Method::Delete, "/api/v1/b/main/pages/" + id, "", {{"if-match", "1"}}).status, 200);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/pages/" + id).status, 404);
}

/* ------------------------------- update ------------------------------- */

TEST_F(ApiTest, ReplaceNeedsIfMatch) {
    const std::string id = this->add("pages", R"({"a":1})");
    const xnote::server::Response response = this->call(Method::Put, "/api/v1/b/main/pages/" + id, R"({"data":{"a":2}})");

    EXPECT_EQ(response.status, 428);
    EXPECT_TRUE(has(response, "api.precondition_required"));
}

TEST_F(ApiTest, ReplaceWithTheRevision) {
    const std::string id = this->add("pages", R"({"a":1})");
    const xnote::server::Response response = this->call(Method::Put, "/api/v1/b/main/pages/" + id, R"({"data":{"a":2}})", {{"if-match", "1"}});

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, "\"rev\":2"));
    EXPECT_TRUE(has(response, "\"a\":2"));
}

TEST_F(ApiTest, IfMatchMayBeQuoted) {
    const std::string id = this->add("pages", "{}");

    EXPECT_EQ(this->call(Method::Put, "/api/v1/b/main/pages/" + id, R"({"data":{}})", {{"if-match", "\"1\""}}).status, 200);
}

TEST_F(ApiTest, MalformedIfMatch) {
    const std::string id = this->add("pages", "{}");

    EXPECT_EQ(this->call(Method::Put, "/api/v1/b/main/pages/" + id, R"({"data":{}})", {{"if-match", "abc"}}).status, 400);
    EXPECT_EQ(this->call(Method::Put, "/api/v1/b/main/pages/" + id, R"({"data":{}})", {{"if-match", "-1"}}).status, 400);
    EXPECT_EQ(this->call(Method::Put, "/api/v1/b/main/pages/" + id, R"({"data":{}})", {{"if-match", ""}}).status, 400);
}

TEST_F(ApiTest, StaleRevisionIsAConflictThatSaysTheCurrentOne) {
    const std::string id = this->add("pages", R"({"a":1})");

    (void)this->call(Method::Put, "/api/v1/b/main/pages/" + id, R"({"data":{"a":2}})", {{"if-match", "1"}});

    const xnote::server::Response response = this->call(Method::Put, "/api/v1/b/main/pages/" + id, R"({"data":{"a":3}})", {{"if-match", "1"}});

    EXPECT_EQ(response.status, 409);
    EXPECT_TRUE(has(response, "storage.conflict"));
    EXPECT_TRUE(has(response, "\"info\":{\"rev\":2}"));
}

TEST_F(ApiTest, UpdateOfAMissingRecord) {
    EXPECT_EQ(this->call(Method::Put, "/api/v1/b/main/pages/none", R"({"data":{}})", {{"if-match", "1"}}).status, 404);
}

TEST_F(ApiTest, PatchMergesTheData) {
    const std::string id = this->add("pages", R"({"a":1,"b":2})");
    const xnote::server::Response response = this->call(Method::Patch, "/api/v1/b/main/pages/" + id, R"({"data":{"b":null,"c":3}})", {{"if-match", "1"}});

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, "\"a\":1"));
    EXPECT_TRUE(has(response, "\"c\":3"));
    EXPECT_FALSE(has(response, "\"b\""));
}

TEST_F(ApiTest, PatchOfAStaleRevision) {
    const std::string id = this->add("pages", "{}");

    (void)this->call(Method::Put, "/api/v1/b/main/pages/" + id, R"({"data":{}})", {{"if-match", "1"}});

    const xnote::server::Response response = this->call(Method::Patch, "/api/v1/b/main/pages/" + id, R"({"data":{"x":1}})", {{"if-match", "1"}});

    EXPECT_EQ(response.status, 409);
    EXPECT_TRUE(has(response, "\"info\":{\"rev\":2}"));
}

/* ------------------------------- delete ------------------------------- */

TEST_F(ApiTest, DeleteNeedsIfMatch) {
    const std::string id = this->add("pages", "{}");

    EXPECT_EQ(this->call(Method::Delete, "/api/v1/b/main/pages/" + id).status, 428);
}

TEST_F(ApiTest, DeleteWithAStaleRevision) {
    const std::string id = this->add("pages", "{}");

    EXPECT_EQ(this->call(Method::Delete, "/api/v1/b/main/pages/" + id, "", {{"if-match", "7"}}).status, 409);
}

TEST_F(ApiTest, DeleteTakesTheAuthorFromTheQuery) {
    const std::string id = this->add("pages", "{}");

    EXPECT_EQ(this->call(Method::Delete, "/api/v1/b/main/pages/" + id + "?author=bob", "", {{"if-match", "1"}}).status, 200);
    EXPECT_EQ(this->_store.lastAuthor.name, "bob");
}

/* ------------------------------- list ------------------------------- */

TEST_F(ApiTest, ListPagesThroughTheCursor) {
    for (int i = 0; i < 5; ++i)
        (void)this->add("pages", "{\"n\":" + std::to_string(i) + "}");

    const xnote::server::Response first = this->call(Method::Get, "/api/v1/b/main/pages?limit=2");

    EXPECT_EQ(first.status, 200);
    EXPECT_TRUE(has(first, "\"id\":\"gen1\""));
    EXPECT_TRUE(has(first, "\"id\":\"gen2\""));
    EXPECT_FALSE(has(first, "\"id\":\"gen3\""));
    EXPECT_TRUE(has(first, "\"next\":\"2\""));
    EXPECT_TRUE(has(first, "\"rev\":5"));

    const xnote::server::Response last = this->call(Method::Get, "/api/v1/b/main/pages?limit=2&cursor=4");

    EXPECT_TRUE(has(last, "\"id\":\"gen5\""));
    EXPECT_TRUE(has(last, "\"next\":null"));
}

TEST_F(ApiTest, ListOfAnEmptyKind) {
    const xnote::server::Response response = this->call(Method::Get, "/api/v1/b/main/tasks");

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, "\"data\":[]"));
}

TEST_F(ApiTest, ListSkipsDeletedRecords) {
    const std::string id = this->add("pages", "{}");

    (void)this->add("pages", "{}");
    (void)this->call(Method::Delete, "/api/v1/b/main/pages/" + id, "", {{"if-match", "1"}});
    EXPECT_FALSE(has(this->call(Method::Get, "/api/v1/b/main/pages"), "\"id\":\"" + id + "\""));
}

TEST_F(ApiTest, ListFields) {
    (void)this->add("pages", R"({"title":"T","body":"long text"})");

    const xnote::server::Response response = this->call(Method::Get, "/api/v1/b/main/pages?fields=title");

    EXPECT_TRUE(has(response, "\"title\":\"T\""));
    EXPECT_FALSE(has(response, "long text"));
}

TEST_F(ApiTest, ListRefusesBadParameters) {
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/pages?limit=abc").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/pages?limit=-1").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/pages?cursor=not-a-position").status, 400); // the store judges what the cursor means
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/pages?cursor=has%20space").status, 400); // refused whichever side decodes it
}

TEST_F(ApiTest, ListLimitAboveTheMaxIsCapped) {
    (void)this->add("pages", "{}");
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/pages?limit=99999").status, 200);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/pages?limit=0").status, 200);
}

/* ------------------------------- events ------------------------------- */

TEST_F(ApiTest, WritesPublishChangeEvents) {
    const std::string id = this->add("pages", "{}");

    (void)this->call(Method::Put, "/api/v1/b/main/pages/" + id, R"({"data":{"a":1}})", {{"if-match", "1"}});
    (void)this->call(Method::Delete, "/api/v1/b/main/pages/" + id, "", {{"if-match", "2"}});
    ASSERT_EQ(this->_events.size(), 3U);
    EXPECT_EQ(this->_events[0].first, "change");
    EXPECT_NE(this->_events[0].second.find("\"op\":\"create\""), std::string::npos);
    EXPECT_NE(this->_events[0].second.find("\"base\":\"main\""), std::string::npos);
    EXPECT_NE(this->_events[1].second.find("\"op\":\"update\""), std::string::npos);
    EXPECT_NE(this->_events[2].second.find("\"op\":\"delete\""), std::string::npos);
}

TEST_F(ApiTest, RefusedWritesPublishNothing) {
    const std::string id = this->add("pages", "{}");

    this->_events.clear();
    (void)this->call(Method::Put, "/api/v1/b/main/pages/" + id, R"({"data":{}})", {{"if-match", "9"}});
    (void)this->call(Method::Post, "/api/v1/b/main/pages", "nope");
    EXPECT_TRUE(this->_events.empty());
}

/* ------------------------------- routes ------------------------------- */

TEST_F(ApiTest, UnknownRouteAndWrongMethod) {
    EXPECT_EQ(this->call(Method::Get, "/api/v1/nothing").status, 404);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/session").status, 405);
}

TEST_F(ApiTest, EncodedIdIsDecodedOnce) {
    (void)this->add("pages", "{}", "a.b-c_d");
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/pages/a%2Eb-c_d").status, 200);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/pages/a%3Ab").status, 400); // %3A is a colon: refused by the id rule
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/pages/a%2Fb").status, 400); // %2F stays inside one segment and fails the id rule
}
