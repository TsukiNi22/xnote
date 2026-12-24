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
##  @file Links.cpp

File Description:
##  Links
\**************************************************************/

#include "xnote/net/FakeClient.hpp"
#include "xnote/links/Links.hpp"
#include "xnote/api/Support.hpp"
#include <gtest/gtest.h>

using utils::exception::ExternalCode;
using tests::api::expectCode;
namespace links = xnote::links;

/* ------------------------------- Status ------------------------------- */

TEST(Links, StatusOfAnAnswer) {
    EXPECT_EQ(links::statusOf(200, 0, 10), links::Status::Ok);
    EXPECT_EQ(links::statusOf(200, 1, 10), links::Status::Redirect);
    EXPECT_EQ(links::statusOf(200, 0, 6000), links::Status::Slow);
    EXPECT_EQ(links::statusOf(403, 0, 10), links::Status::Ok);
    EXPECT_EQ(links::statusOf(410, 0, 10), links::Status::Gone);
    EXPECT_EQ(links::statusOf(503, 0, 10), links::Status::Dead);
    EXPECT_EQ(links::nameOf(links::Status::Archived), "archived");
}

TEST(Links, ArchivedCopyOfTheArchiveOnly) {
    EXPECT_EQ(links::archivedCopy(R"({"archived_snapshots":{"closest":{"available":true,"url":"http://web.archive.org/web/1/x"}}})"), "https://web.archive.org/web/1/x");
    EXPECT_EQ(links::archivedCopy(R"({"archived_snapshots":{"closest":{"available":true,"url":"https://other.example/x"}}})"), "");
    EXPECT_EQ(links::archivedCopy(R"({"archived_snapshots":{}})"), "");
    EXPECT_EQ(links::archivedCopy("nope"), "");
}

/* ------------------------------- Requests ------------------------------- */

TEST(Links, DeadLinkOffersItsCopy) {
    tests::net::FakeClient client;

    client.answer("", 404, "text/html");
    client.answer(R"({"archived_snapshots":{"closest":{"available":true,"url":"https://web.archive.org/web/1/x"}}})");
    const links::Check result = links::check(client, "https://example.org/a?utm_source=x", "socks5h://127.0.0.1:9050");

    EXPECT_EQ(result.status, links::Status::Archived);
    EXPECT_EQ(result.code, 404);
    ASSERT_EQ(client.calls.size(), 2U);
    EXPECT_EQ(client.calls[0].url, "https://example.org/a");
    EXPECT_EQ(client.proxies[1], "socks5h://127.0.0.1:9050");
}

TEST(Links, NoAnswerIsADeadLink) {
    tests::net::FakeClient client;

    EXPECT_EQ(links::check(client, "https://example.org/", "").status, links::Status::Dead);
    expectCode([&] {(void)links::check(client, "file:///etc/hosts", "");}, ExternalCode::NetInvalidUrl);
}

TEST(Links, SnapshotOfAPageOnly) {
    tests::net::FakeClient client;

    client.answer("<title>T</title><p>x</p>", 200, "text/html; charset=utf-8");
    const links::Snapshot snapshot = links::read(client, "https://example.org/", "");

    EXPECT_EQ(snapshot.page.title, "T");
    EXPECT_EQ(snapshot.sha256.size(), 64U);
    client.answer("{}", 200, "application/json");
    expectCode([&] {(void)links::read(client, "https://example.org/", "");}, ExternalCode::NetRequestFailed);
    client.answer("", 500, "text/html");
    expectCode([&] {(void)links::read(client, "https://example.org/", "");}, ExternalCode::NetRequestFailed);
}
