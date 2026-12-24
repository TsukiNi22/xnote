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
##  @file Filter.cpp

File Description:
##  Filter
\**************************************************************/

#include "xnote/links/Filter.hpp"
#include <gtest/gtest.h>

/* ------------------------------- Filter ------------------------------- */

TEST(LinksFilter, TrackersWithTheirSubDomains) {
    EXPECT_TRUE(xnote::links::isTracker("doubleclick.net"));
    EXPECT_TRUE(xnote::links::isTracker("stats.doubleclick.net"));
    EXPECT_FALSE(xnote::links::isTracker("notdoubleclick.net"));
    EXPECT_FALSE(xnote::links::isTracker("example.org"));
}

TEST(LinksFilter, AdNamesAreWholeWords) {
    EXPECT_TRUE(xnote::links::isAdName("box ad-slot"));
    EXPECT_TRUE(xnote::links::isAdName("Cookie_bar"));
    EXPECT_FALSE(xnote::links::isAdName("header shadow address"));
}

TEST(LinksFilter, TrackingParametersRemoved) {
    EXPECT_EQ(xnote::links::cleanUrl("https://example.org/a?utm_source=x&id=2&fbclid=y#top"), "https://example.org/a?id=2");
    EXPECT_EQ(xnote::links::cleanUrl("https://example.org/a?gclid=1"), "https://example.org/a");
    EXPECT_EQ(xnote::links::cleanUrl("javascript:alert(1)"), "");
}
