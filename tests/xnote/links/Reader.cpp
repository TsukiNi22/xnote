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
##  @file Reader.cpp

File Description:
##  Reader
\**************************************************************/

#include "xnote/links/Reader.hpp"
#include <gtest/gtest.h>
#include <string>

static bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

/* ------------------------------- Reader ------------------------------- */

TEST(LinksReader, KeepsTheTextOfTheArticle) {
    const xnote::links::Page page = xnote::links::readPage(
        "<html><head><title>Title</title><meta property='og:site_name' content='Site'></head><body><nav>menu</nav>"
        "<article><h1>Head</h1><p onclick='x()' style='a'>One &amp; <a href='/two?utm_id=1'>two</a></p></article></body></html>",
        "https://example.org/page");

    EXPECT_EQ(page.title, "Title");
    EXPECT_EQ(page.site, "Site");
    EXPECT_EQ(page.html, "<h1>Head</h1><p>One &amp; <a href=\"https://example.org/two\" rel=\"noreferrer noopener\">two</a></p>");
}

TEST(LinksReader, DropsWhatRunsOrTracks) {
    const xnote::links::Page page = xnote::links::readPage(
        "<body><script>bad()</script><img src='x'><iframe></iframe><div class='ad'>buy</div>"
        "<p><a href='javascript:x()'>js</a> <a href='https://doubleclick.net/c'>ad</a></p>&lt;script&gt;</body>",
        "https://example.org/");

    EXPECT_FALSE(has(page.html, "bad()"));
    EXPECT_FALSE(has(page.html, "buy"));
    EXPECT_FALSE(has(page.html, "href"));
    EXPECT_FALSE(has(page.html, "<script"));
    EXPECT_TRUE(has(page.html, "&lt;script&gt;"));
    EXPECT_GE(page.removed, 4U);
    EXPECT_EQ(page.site, "example.org");
}

TEST(LinksReader, DeepTreeIsBounded) {
    std::string html;

    for (int i = 0; i < 5000; ++i)
        html += "<div>";
    EXPECT_NO_THROW((void)xnote::links::readPage(html + "x", "https://example.org/"));
}
