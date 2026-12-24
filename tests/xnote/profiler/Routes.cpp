/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Routes.cpp

File Description:
##  Tests of the Profiler over the HTTP API
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/api/routes/ProfilerRoutes.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/server/Router.hpp"
#include "xnote/api/Support.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/api/Api.hpp"
#include <gtest/gtest.h>
#include <unordered_map>
#include <string_view>
#include <string>

namespace {

using xnote::server::Method;

bool has(const std::string& text, const std::string_view part)
{
    return text.find(part) != std::string::npos;
}

class ProfilerRoutesTest: public ::testing::Test {
    protected:
        xnote::server::Router _router;
        xnote::api::Api _api;
        tests::api::FakeStore _store;
        tests::api::FakeStore _other;
        xnote::api::ProfilerRoutes _profiler{_api};

        void SetUp(void) override
        {
            xnote::api::BaseInfo info;

            info.id = "case";
            info.name = "Case";
            info.mode = "profiler";
            this->_profiler.install(this->_router);
            this->_api.install(this->_router);
            this->_api.addBase(info, this->_store);
            info.id = "notes";
            info.mode = "notebook";
            this->_api.addBase(info, this->_other);
        }

        xnote::server::Response call(const Method method, const std::string& path, const std::string& body = "", const std::unordered_map<std::string, std::string>& query = {})
        {
            xnote::server::Request request;

            request.method = method;
            request.path = "/api/v1" + path;
            request.body = body;
            request.query = query;
            return this->_router.dispatch(request);
        }
};

} // namespace

TEST_F(ProfilerRoutesTest, records_are_checked_and_stamped)
{
    const xnote::server::Response created = this->call(Method::Post, "/b/case/entities", R"({"author":"Ada","id":"ada","data":{"type":"person","name":"Ada Example","born":"1981-06-14","attrs":[{"key":"job","value":"clerk"}]}})");

    ASSERT_EQ(created.status, 201) << created.body;
    EXPECT_TRUE(has(created.body, "\"author\":\"Ada\"")) << created.body;
    EXPECT_EQ(this->call(Method::Post, "/b/case/entities", R"({"author":"Ada","data":{"type":"person"}})").status, 400);

    const xnote::server::Response sheet = this->call(Method::Get, "/b/case/profiler/sheet", "", {{"entity", "ada"}});
    const xnote::server::Response answer = this->call(Method::Get, "/b/case/profiler/answer", "", {{"entity", "ada"}, {"q", "job"}});
    const xnote::server::Response found = this->call(Method::Get, "/b/case/profiler/goto", "", {{"entity", "ada"}, {"q", "18 years"}});

    EXPECT_TRUE(has(sheet.body, "Ada Example")) << sheet.body;
    EXPECT_TRUE(has(answer.body, "clerk")) << answer.body;
    EXPECT_TRUE(has(found.body, "1999-06-14")) << found.body;
}

TEST_F(ProfilerRoutesTest, refuses_other_bases_and_unknown_entities)
{
    EXPECT_EQ(this->call(Method::Get, "/b/notes/profiler/sheet", "", {{"entity", "ada"}}).status, 404);
    EXPECT_EQ(this->call(Method::Get, "/b/case/profiler/sheet", "", {{"entity", "nobody"}}).status, 404);
    EXPECT_EQ(this->call(Method::Get, "/b/case/profiler/answer", "", {{"entity", "nobody"}}).status, 400);
}

TEST_F(ProfilerRoutesTest, the_text_tool_needs_no_base)
{
    const xnote::server::Response sets = this->call(Method::Get, "/profiler/text/sets");
    const xnote::server::Response out = this->call(Method::Post, "/profiler/text", R"({"text":"send it asap","set":"cleanup","mode":"correct"})");

    EXPECT_TRUE(has(sets.body, "cleanup")) << sets.body;
    EXPECT_EQ(out.status, 200) << out.body;
    EXPECT_TRUE(has(out.body, "as soon as possible")) << out.body;
    EXPECT_EQ(this->call(Method::Post, "/profiler/text", std::string(300 * 1024, 'a')).status, 413);
}
