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
##  Tests of the Vault over the HTTP API: no secret leaves but through reveal
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/api/routes/VaultRoutes.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/server/Router.hpp"
#include "xnote/api/Support.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/api/Api.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <string>

namespace {

using xnote::server::Method;

const std::string SECRET = "fake-Passw0rd-for-tests";
const std::string ENTRY = R"({"author":"Ada example","id":"mail","data":{"type":"account","title":"Example mail","fields":[{"key":"password","value":")" + SECRET
    + R"(","secret":true}],"totp":{"secret":"GEZDGNBVGY3TQOJQ"}}})";

bool has(const std::string& text, const std::string_view part)
{
    return text.find(part) != std::string::npos;
}

class VaultRoutesTest: public ::testing::Test {
    protected:
        xnote::server::Router _router;
        xnote::api::Api _api;
        tests::api::FakeStore _store;
        xnote::api::VaultRoutes _vault{_api};

        void SetUp(void) override
        {
            xnote::api::BaseInfo info;

            info.id = "main";
            info.name = "Accounts";
            info.mode = "vault";
            this->_vault.install(this->_router);
            this->_api.install(this->_router);
            this->_api.addBase(info, this->_store);
        }

        xnote::server::Response call(const Method method, const std::string& path, const std::string& body = "", const std::string& match = "")
        {
            xnote::server::Request request;

            request.method = method;
            request.path = "/api/v1" + path;
            request.body = body;
            if (!match.empty()) request.headers["if-match"] = match;
            return this->_router.dispatch(request);
        }
};

} // namespace

TEST_F(VaultRoutesTest, records_never_carry_a_secret)
{
    const xnote::server::Response created = this->call(Method::Post, "/b/main/entries", ENTRY);

    ASSERT_EQ(created.status, 201) << created.body;
    for (const xnote::server::Response& response: {created, this->call(Method::Get, "/b/main/entries"), this->call(Method::Get, "/b/main/entries/mail")}) {
        EXPECT_FALSE(has(response.body, SECRET)) << response.body;
        EXPECT_FALSE(has(response.body, "GEZDGNBVGY3TQOJQ")) << response.body;
    }

    const xnote::server::Response patched = this->call(Method::Patch, "/b/main/entries/mail", R"({"author":"Ada example","data":{"title":"Renamed"}})", "1");

    ASSERT_EQ(patched.status, 200) << patched.body;
    EXPECT_FALSE(has(patched.body, SECRET));
    EXPECT_TRUE(has(this->_store.get("entries", "mail")->data, SECRET)); // kept in the base
}

TEST_F(VaultRoutesTest, reveal_totp_and_audit)
{
    ASSERT_EQ(this->call(Method::Post, "/b/main/entries", ENTRY).status, 201);

    const xnote::server::Response revealed = this->call(Method::Post, "/b/main/entries/mail/reveal", R"({"field":"password"})");

    EXPECT_EQ(revealed.status, 200) << revealed.body;
    EXPECT_TRUE(has(revealed.body, "ZmFrZS1QYXNzdzByZC1mb3ItdGVzdHM="));
    EXPECT_EQ(this->call(Method::Post, "/b/main/entries/mail/reveal", R"({"field":"none"})").status, 404);
    EXPECT_TRUE(has(this->call(Method::Post, "/b/main/entries/mail/totp").body, "\"code\""));

    const xnote::server::Response audit = this->call(Method::Get, "/b/main/vault/audit");

    EXPECT_EQ(audit.status, 200) << audit.body;
    EXPECT_FALSE(has(audit.body, SECRET));
}

TEST_F(VaultRoutesTest, generate_and_hash)
{
    for (const std::string body: {R"({"type":"password"})", R"({"type":"passphrase"})", R"({"type":"token","bytes":16,"format":"hex"})"})
        EXPECT_EQ(this->call(Method::Post, "/vault/generate", body).status, 200) << body;
    EXPECT_EQ(this->call(Method::Post, "/vault/generate", R"({"type":"nothing"})").status, 400);

    xnote::server::Request request;

    request.method = Method::Post;
    request.path = "/api/v1/vault/hash";
    request.query["steps"] = "sha256";
    request.body = "abc";
    EXPECT_TRUE(has(this->_router.dispatch(request).body, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    EXPECT_EQ(this->call(Method::Post, "/vault/hash", "abc").status, 400); // no steps
}
