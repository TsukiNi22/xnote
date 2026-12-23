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
##  @file Links.cpp

File Description:
##  Unit tests of the [[links]] reader
\**************************************************************/

#include "xnote/notebook/content/Links.hpp"
#include <gtest/gtest.h>
#include <string>

using xnote::notebook::Links;

TEST(Links, ParseTargetHeadingAlias) {
    const std::vector<xnote::notebook::Link> links = Links::parse("See [[Home]], [[Plan#Budget]] and [[Plan#Goals|the goals]] or [[Other|alias]].");

    ASSERT_EQ(links.size(), 4u);
    EXPECT_EQ(links[0].target, "Home");
    EXPECT_EQ(links[1].target, "Plan");
    EXPECT_EQ(links[1].heading, "Budget");
    EXPECT_EQ(links[2].heading, "Goals");
    EXPECT_EQ(links[2].alias, "the goals");
    EXPECT_EQ(links[3].target, "Other");
    EXPECT_EQ(links[3].alias, "alias");
}

TEST(Links, ParseKeepsOrderAndDuplicates) {
    const std::vector<xnote::notebook::Link> links = Links::parse("[[B]] [[A]] [[B]]");

    ASSERT_EQ(links.size(), 3u);
    EXPECT_EQ(links[0].target, "B");
    EXPECT_EQ(links[2].target, "B");
}

TEST(Links, ParseSkipsCodeSpansAndFences) {
    const std::string body = "`[[Inline]]` and [[Real]]\n```\n[[Fenced]]\n```\n~~~\n[[Tilde]]\n~~~\n[[After]]";
    const std::vector<xnote::notebook::Link> links = Links::parse(body);

    ASSERT_EQ(links.size(), 2u);
    EXPECT_EQ(links[0].target, "Real");
    EXPECT_EQ(links[1].target, "After");
}

TEST(Links, ParseIgnoresBrokenAndEmpty) {
    EXPECT_TRUE(Links::parse("").empty());
    EXPECT_TRUE(Links::parse("[[]] [[  ]] [[|alias]] [[unclosed").empty());
    EXPECT_TRUE(Links::parse("[single] [ [x] ]").empty());
}

TEST(Links, ParseTrimsTarget) {
    const std::vector<xnote::notebook::Link> links = Links::parse("[[  Spaced   title ]]");

    ASSERT_EQ(links.size(), 1u);
    EXPECT_EQ(links[0].target, "Spaced   title");
}

TEST(Links, ParseStopsAtTheLimit) {
    std::string body;

    for (int i = 0; i < 50; i++) body += "[[P" + std::to_string(i) + "]] ";
    EXPECT_EQ(Links::parse(body, 10).size(), 10u);
    EXPECT_EQ(Links::parse(body).size(), 50u);
}

TEST(Links, FoldIsTheKeyOfATitle) {
    EXPECT_EQ(Links::fold("  Lanternfish   PROJECT "), "lanternfish project");
    EXPECT_EQ(Links::fold("A\tb\nc"), "a b c");
    EXPECT_EQ(Links::fold(""), "");
    EXPECT_EQ(Links::fold("Été"), "Été"); // only ASCII is folded
}

TEST(Links, SlugIsAValidStorageId) {
    EXPECT_EQ(Links::slug("Garden plan 2027"), "garden-plan-2027");
    EXPECT_EQ(Links::slug("  --Hello,  World!-- "), "hello-world");
    EXPECT_EQ(Links::slug("a.b_c"), "a.b_c");
    EXPECT_EQ(Links::slug("日本"), "x-e697a5e69cac"); // no ASCII left: hexadecimal of the bytes
    EXPECT_LE(Links::slug(std::string(500, 'a')).size(), 128u);
    EXPECT_EQ(Links::slug("A  B"), Links::slug("a b"));
}
