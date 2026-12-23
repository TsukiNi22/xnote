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
##  @file Page.cpp

File Description:
##  Unit tests of the reads of a page or a journal entry
\**************************************************************/

#include "xnote/notebook/content/Page.hpp"
#include <gtest/gtest.h>
#include <string>

using xnote::notebook::Page;

namespace {

const std::string json = R"({"title":"Home","lang":"en","body":"See [[A]]","tr":{"fr":{"title":"Accueil","body":"Voir [[B]] et [[A]]"},"de":{"body":"Siehe [[C]]"}}})";

} // namespace

TEST(Page, StringAndLang) {
    EXPECT_EQ(Page::string(json, "title"), "Home");
    EXPECT_EQ(Page::string(json, "missing"), "");
    EXPECT_EQ(Page::string(json, "tr"), ""); // not a text
    EXPECT_EQ(Page::lang(json), "en");
    EXPECT_EQ(Page::lang(R"({"title":"x"})"), "en");
    EXPECT_EQ(Page::lang(R"({"lang":"fr"})"), "fr");
}

TEST(Page, TitlesOfEveryLanguage) {
    const std::vector<std::string> titles = Page::titles(json);

    ASSERT_EQ(titles.size(), 2u); // "de" has no title
    EXPECT_EQ(titles[0], "Home");
    EXPECT_EQ(titles[1], "Accueil");
    EXPECT_EQ(Page::titles(R"({"title":"X","tr":{"fr":{"title":"X","body":"b"}}})").size(), 1u); // no doubles
}

TEST(Page, LinksOfEveryBody) {
    const std::vector<xnote::notebook::Link> links = Page::links(json);

    ASSERT_EQ(links.size(), 4u);
    EXPECT_EQ(links[0].target, "A");
    EXPECT_EQ(Page::bodies(json).size(), 3u);
}

TEST(Page, TextFallsBackToTheSource) {
    EXPECT_EQ(Page::text(json, "fr", true), "Accueil");
    EXPECT_EQ(Page::text(json, "fr", false), "Voir [[B]] et [[A]]");
    EXPECT_EQ(Page::text(json, "de", true), "Home"); // no title in German
    EXPECT_EQ(Page::text(json, "de", false), "Siehe [[C]]");
    EXPECT_EQ(Page::text(json, "es", false), "See [[A]]");
}

TEST(Page, UnreadableJsonGivesNothing) {
    EXPECT_EQ(Page::string("nope", "title"), "");
    EXPECT_EQ(Page::lang("[1]"), "en");
    EXPECT_TRUE(Page::titles("nope").empty());
    EXPECT_TRUE(Page::links("{").empty());
    EXPECT_EQ(Page::text("nope", "fr", true), "");
}
