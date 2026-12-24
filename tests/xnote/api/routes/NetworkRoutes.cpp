/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file NetworkRoutes.cpp

File Description:
##  NetworkRoutes
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/api/routes/NetworkRoutes.hpp"
#include "xnote/net/IProxySource.hpp"
#include "xnote/net/FakeClient.hpp"
#include "xnote/server/Router.hpp"
#include "xnote/api/Support.hpp"
#include "xnote/osint/Tools.hpp"
#include "xnote/api/Api.hpp"
#include <gtest/gtest.h>
#include <string>
#include <vector>

using xnote::server::Method;
using xnote::server::Response;

namespace {

class FakeProxy final: public xnote::net::IProxySource {
    public:
        int started = 0;
        std::string tor(void) override              {this->started++; return "socks5h://127.0.0.1:9050";};
        xnote::net::TorStatus status(void) override {return {true, false, 0, "embedded"};};
};

class FakeRunner final: public xnote::osint::IToolRunner {
    public:
        std::vector<xnote::osint::ToolStatus> detect(void) const override                   {return {{"whois", "", false}};};
        xnote::osint::Answer run(const xnote::osint::LookupRequest& request) const override {return {request.tool, request.seedType, request.seed, {{"registrar", "Fake"}}, "raw", "print"};};
};

class NetworkRoutesTest: public ::testing::Test {
    protected:
        tests::api::FakeStore _store;
        tests::net::FakeClient _client;
        FakeProxy _proxy;
        FakeRunner _runner;
        xnote::server::Router _router;
        xnote::api::Api _api;
        xnote::api::NetworkRoutes _routes{_api, _client, _proxy, _runner};

        void open(const std::string& mode = "profiler", const int level = 0)
        {
            xnote::api::BaseInfo info;
            info.id = "main";
            info.name = "Test";
            info.mode = mode;
            info.level = level;
            this->_api.install(this->_router);
            this->_api.addBase(info, this->_store);
            this->_routes.install(this->_router);
        }

        Response call(const Method method, const std::string& path, const std::string& body = "")
        {
            xnote::server::Request request;
            request.method = method;
            request.path = "/api/v1/b/main/" + path;
            request.body = body;
            return this->_router.dispatch(request);
        }
};

bool has(const Response& response, const std::string& text)
{
    return response.body.find(text) != std::string::npos;
}

} // namespace

/* ------------------------------- Settings ------------------------------- */

TEST_F(NetworkRoutesTest, DirectRouteNeedsTheConfirmation) {
    this->open();
    EXPECT_TRUE(has(this->call(Method::Get, "network"), "\"route\":\"tor\""));
    EXPECT_EQ(this->call(Method::Put, "network", R"({"route":"direct"})").status, 409);
    EXPECT_EQ(this->call(Method::Put, "network", R"({"route":"direct","confirm":true})").status, 200);
    EXPECT_TRUE(has(this->call(Method::Get, "network"), "\"route\":\"direct\""));
}

TEST_F(NetworkRoutesTest, APairedDeviceDoesNotChooseTheSearxInstance) {
    this->open();

    xnote::server::Request request;

    request.method = Method::Put;
    request.path = "/api/v1/b/main/network";
    request.remote = true;
    request.body = R"({"searxng":"http://127.0.0.1:9/"})";
    EXPECT_EQ(this->_router.dispatch(request).status, 403);
    EXPECT_FALSE(has(this->call(Method::Get, "network"), "127.0.0.1:9/"));
    request.body = R"({"searxng":""})"; // unchanged: the other settings stay reachable
    EXPECT_EQ(this->_router.dispatch(request).status, 200);
}

TEST_F(NetworkRoutesTest, KeyNeverSentBack) {
    this->open();
    EXPECT_EQ(this->call(Method::Put, "network", R"({"hibpKey":"fake-key"})").status, 200);
    EXPECT_FALSE(has(this->call(Method::Get, "network"), "fake-key"));
    EXPECT_TRUE(has(this->call(Method::Get, "network"), "\"hasHibpKey\":true"));
}

/* ------------------------------- Requests ------------------------------- */

TEST_F(NetworkRoutesTest, TorByDefault) {
    this->open();
    this->_client.answer("", 200, "text/html");
    EXPECT_TRUE(has(this->call(Method::Post, "links/check", R"({"url":"https://example.org/"})"), "\"status\":\"ok\""));
    EXPECT_EQ(this->_proxy.started, 1);
    ASSERT_EQ(this->_client.proxies.size(), 1U);
    EXPECT_EQ(this->_client.proxies[0], "socks5h://127.0.0.1:9050");
}

TEST_F(NetworkRoutesTest, NothingSentFromAVaultOrADisabledSource) {
    this->open("vault", 1);
    EXPECT_EQ(this->call(Method::Post, "links/check", R"({"url":"https://example.org/"})").status, 403);
    EXPECT_EQ(this->call(Method::Post, "osint/run", R"({"tool":"whois","seedType":"domain","seed":"example.org"})").status, 403);
    EXPECT_TRUE(this->_client.calls.empty());
}

TEST_F(NetworkRoutesTest, SensitiveBaseStaysOff) {
    this->open("profiler", 2);
    EXPECT_EQ(this->call(Method::Post, "websearch", R"({"tab":"words","query":"note"})").status, 403);
    EXPECT_TRUE(this->_client.calls.empty());
    EXPECT_EQ(this->_proxy.started, 0);
}

TEST_F(NetworkRoutesTest, ToolsAndLookups) {
    this->open();
    EXPECT_TRUE(has(this->call(Method::Get, "osint/tools"), "\"installed\":false"));
    EXPECT_TRUE(has(this->call(Method::Post, "osint/run", R"({"tool":"whois","seedType":"domain","seed":"example.org"})"), "\"name\":\"Fake\""));
    EXPECT_TRUE(has(this->call(Method::Post, "osint/run", R"({"tool":"libphonenumber","seedType":"phone","seed":"+33 1 99 00 00 00"})"), "France"));
    EXPECT_EQ(this->_proxy.started, 1); // nothing for the offline lookup
}

TEST_F(NetworkRoutesTest, BadRequests) {
    this->open();
    EXPECT_EQ(this->call(Method::Post, "websearch", R"({"tab":"other","query":"x"})").status, 400);
    EXPECT_EQ(this->call(Method::Post, "websearch", "[]").status, 400);
    EXPECT_EQ(this->call(Method::Post, "links/reader", R"({"url":"ftp://example.org/"})").status, 400);
}
