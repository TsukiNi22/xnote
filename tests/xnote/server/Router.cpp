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
##  @file Router.cpp

File Description:
##  Unit tests of the router: matching, parameters, 404, 405, percent decoding
\**************************************************************/

#include "xnote/server/Router.hpp"
#include "xnote/api/Support.hpp"
#include <gtest/gtest.h>
#include <string>

using xnote::server::Method;
using Code = utils::exception::ExternalCode;

/* ------------------------------- helpers ------------------------------- */

namespace {

xnote::server::Handler reply(const std::string& body)
{
    return [body](const xnote::server::Request& request) {
        xnote::server::Response response;

        response.body = body;
        for (const auto &[name, value]: request.params)
            response.body += "|" + name + "=" + value;
        return response;
    };
}

xnote::server::Response call(const xnote::server::Router& router, const Method method, const std::string& path)
{
    xnote::server::Request request;

    request.method = method;
    request.path = path;
    return router.dispatch(request);
}

} // namespace

/* ------------------------------- Router ------------------------------- */

TEST(Router, MatchesALiteralPath) {
    xnote::server::Router router;

    router.add(Method::Get, "/api/v1/session", reply("session"));
    EXPECT_EQ(call(router, Method::Get, "/api/v1/session").body, "session");
}

TEST(Router, ParametersAreCaptured) {
    xnote::server::Router router;

    router.add(Method::Get, "/b/{b}/{kind}", reply("list"));
    EXPECT_NE(call(router, Method::Get, "/b/main/pages").body.find("|b=main"), std::string::npos);
    EXPECT_NE(call(router, Method::Get, "/b/main/pages").body.find("|kind=pages"), std::string::npos);
}

TEST(Router, TheMostLiteralRouteWins) {
    xnote::server::Router router;

    router.add(Method::Get, "/b/{b}/{kind}", reply("generic"));
    router.add(Method::Get, "/b/{b}/events", reply("events"));
    EXPECT_EQ(call(router, Method::Get, "/b/main/events").body.substr(0, 6), "events");
    EXPECT_EQ(call(router, Method::Get, "/b/main/pages").body.substr(0, 7), "generic");
}

TEST(Router, UnknownPathIs404) {
    xnote::server::Router router;

    router.add(Method::Get, "/a", reply("a"));

    const xnote::server::Response response = call(router, Method::Get, "/b");

    EXPECT_EQ(response.status, 404);
    EXPECT_NE(response.body.find("server.not_found"), std::string::npos);
    EXPECT_EQ(call(router, Method::Get, "/a/b").status, 404);
    EXPECT_EQ(call(router, Method::Get, "/").status, 404);
}

TEST(Router, WrongMethodIs405WithAllow) {
    xnote::server::Router router;

    router.add(Method::Get, "/a", reply("get"));
    router.add(Method::Delete, "/a", reply("delete"));

    const xnote::server::Response response = call(router, Method::Post, "/a");

    EXPECT_EQ(response.status, 405);
    EXPECT_NE(response.body.find("server.method_not_allowed"), std::string::npos);
    EXPECT_NE(response.headers.at("Allow").find("GET"), std::string::npos);
    EXPECT_NE(response.headers.at("Allow").find("DELETE"), std::string::npos);
}

TEST(Router, EmptyAndRepeatedSlashesMatchNothing) {
    xnote::server::Router router;

    router.add(Method::Get, "/a/{x}", reply("a"));
    EXPECT_EQ(call(router, Method::Get, "/a//").status, 404);
    EXPECT_EQ(call(router, Method::Get, "/a/").status, 404);
    EXPECT_EQ(call(router, Method::Get, "//a/x").status, 404);
    EXPECT_EQ(call(router, Method::Get, "a/x").status, 404);
}

TEST(Router, ParametersArePercentDecoded) {
    xnote::server::Router router;

    router.add(Method::Get, "/p/{x}", reply("r"));
    EXPECT_NE(call(router, Method::Get, "/p/a%20b").body.find("x=a b"), std::string::npos);
}

TEST(Router, DecodeRules) {
    EXPECT_EQ(xnote::server::Router::decode("plain"), "plain");
    EXPECT_EQ(xnote::server::Router::decode("a%41%7a"), "aAz");
    EXPECT_EQ(xnote::server::Router::decode("%2F"), "/");
    tests::api::expectCode([] {(void)xnote::server::Router::decode("%4");}, Code::ApiBadRequest);
    tests::api::expectCode([] {(void)xnote::server::Router::decode("%zz");}, Code::ApiBadRequest);
    tests::api::expectCode([] {(void)xnote::server::Router::decode("a%00b");}, Code::ApiBadRequest);
    tests::api::expectCode([] {(void)xnote::server::Router::decode("%");}, Code::ApiBadRequest);
}

TEST(Router, BadEscapeInThePathThrows) {
    xnote::server::Router router;

    router.add(Method::Get, "/p/{x}", reply("r"));
    tests::api::expectCode([&] {(void)call(router, Method::Get, "/p/%zz");}, Code::ApiBadRequest);
}

TEST(Router, InvalidPatternsAreRefused) {
    xnote::server::Router router;

    tests::api::expectCode([&] {router.add(Method::Get, "no-slash", reply("r"));}, Code::ServerInvalidPattern);
    tests::api::expectCode([&] {router.add(Method::Get, "/a//b", reply("r"));}, Code::ServerInvalidPattern);
    tests::api::expectCode([&] {router.add(Method::Get, "/a/{open", reply("r"));}, Code::ServerInvalidPattern);
    tests::api::expectCode([&] {router.add(Method::Get, "/a/x{y}", reply("r"));}, Code::ServerInvalidPattern);
    tests::api::expectCode([&] {router.add(Method::Get, "/a", nullptr);}, Code::ServerInvalidPattern);
}
