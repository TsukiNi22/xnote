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
##  @file Search.cpp

File Description:
##  Search
\**************************************************************/

#include "xnote/net/search/Search.hpp"
#include "xnote/net/FakeClient.hpp"
#include "xnote/api/Support.hpp"
#include <gtest/gtest.h>
#include <string>
#include <vector>

using utils::exception::ExternalCode;
using tests::api::expectCode;
namespace search = xnote::net::search;

/* ------------------------------- Parsers ------------------------------- */

TEST(NetSearch, TabsAndPlainText) {
    search::Tab tab = search::Tab::Web;

    EXPECT_TRUE(search::tabOf("archive", tab));
    EXPECT_EQ(tab, search::Tab::Archive);
    EXPECT_FALSE(search::tabOf("other", tab));
    EXPECT_EQ(search::plainText("<b>Ines</b> &amp; &lt;x&gt;"), "Ines & <x>");
}

TEST(NetSearch, WebResultsKeepWebAddressesOnly) {
    const std::vector<search::Result> results = search::resultsOf(search::Tab::Web,
        R"j({"results":[{"title":"<i>One</i>","url":"https://example.org/1","content":"text"},{"title":"Two","url":"javascript:alert(1)"}]})j", "one");

    ASSERT_EQ(results.size(), 1U);
    EXPECT_EQ(results[0].title, "One");
    EXPECT_EQ(results[0].source, "SearXNG");
}

TEST(NetSearch, OpenLicensedImagesOnly) {
    const std::vector<search::Result> results = search::resultsOf(search::Tab::Images,
        R"({"results":[{"title":"a","foreign_landing_url":"https://example.org/a","license":"by-sa","creator":"Ines"},)"
        R"({"title":"b","foreign_landing_url":"https://example.org/b","license":"by-nc"}]})", "a");

    ASSERT_EQ(results.size(), 1U);
    EXPECT_EQ(results[0].license, "CC BY-SA");
    EXPECT_EQ(results[0].author, "Ines");
}

TEST(NetSearch, WordsPlacesAndArchive) {
    const std::vector<search::Result> words = search::resultsOf(search::Tab::Words, R"({"en":[{"partOfSpeech":"Noun","definitions":[{"definition":"a <a>note</a>"}]}]})", "note");
    const std::vector<search::Result> places = search::resultsOf(search::Tab::Places, R"([{"display_name":"Town, Country","osm_type":"node","osm_id":12,"lat":"1.5","lon":"2.5"}])", "town");
    const std::vector<search::Result> archive = search::resultsOf(search::Tab::Archive,
        R"([["timestamp","original","statuscode","length"],["20260101120000","https://example.org/","200","10"]])", "example.org");

    ASSERT_EQ(words.size(), 1U);
    EXPECT_EQ(words[0].snippet, "a note");
    ASSERT_EQ(places.size(), 1U);
    EXPECT_EQ(places[0].url, "https://www.openstreetmap.org/node/12");
    ASSERT_EQ(archive.size(), 1U);
    EXPECT_EQ(archive[0].date, "2026-01-01");
    EXPECT_EQ(archive[0].url, "https://web.archive.org/web/20260101120000/https://example.org/");
    EXPECT_TRUE(search::resultsOf(search::Tab::Web, "<html>", "x").empty());
}

/* ------------------------------- Requests ------------------------------- */

TEST(NetSearch, LocalInstanceIsReachedDirectly) {
    tests::net::FakeClient client;

    client.answer(R"({"results":[]})");
    EXPECT_TRUE(search::search(client, {search::Tab::Web, "a b", "socks5h://127.0.0.1:9050", "http://127.0.0.1:8888"}).empty());
    ASSERT_EQ(client.calls.size(), 1U);
    EXPECT_EQ(client.calls[0].url, "http://127.0.0.1:8888/search?format=json&q=a%20b");
    EXPECT_TRUE(client.calls[0].allowLocal);
    EXPECT_EQ(client.proxies[0], "");
}

TEST(NetSearch, FailedRequests) {
    tests::net::FakeClient client;

    expectCode([&] {(void)search::search(client, {search::Tab::Web, "x", "", ""});}, ExternalCode::NetInvalidUrl);
    client.answer("", 500);
    expectCode([&] {(void)search::search(client, {search::Tab::Places, "x", ""});}, ExternalCode::NetRequestFailed);
    client.answer("missing", 404);
    EXPECT_TRUE(search::search(client, {search::Tab::Words, "x", ""}).empty());
}
