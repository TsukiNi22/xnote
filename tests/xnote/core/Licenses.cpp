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
##  @file Licenses.cpp

File Description:
##  Unit tests of the third-party list (--licenses)
\**************************************************************/

#include "xnote/core/Licenses.hpp"
#include <gtest/gtest.h>
#include <sstream>
#include <fstream>
#include <string>
#include <set>

#ifndef XNOTE_VERSION
    #error "XNOTE_VERSION is defined by the CMakeLists.txt (project version)"
#endif

/* ------------------------------- Licenses ------------------------------- */

TEST(Licenses, EveryEntryIsComplete) {
    std::set<std::string_view> names;

    ASSERT_FALSE(xnote::core::third_party().empty());
    for (const xnote::core::ThirdParty& code: xnote::core::third_party()) {
        EXPECT_FALSE(code.name.empty());
        EXPECT_FALSE(code.version.empty()) << code.name;
        EXPECT_FALSE(code.license.empty()) << code.name;
        EXPECT_TRUE(code.url.starts_with("https://")) << code.name;
        EXPECT_TRUE(names.insert(code.name).second) << "twice: " << code.name;
    }
}

TEST(Licenses, PrintOneLinePerEntry) {
    std::ostringstream os;
    std::size_t lines = 0;

    xnote::core::print_licenses(os);
    const std::string out = os.str();
    for (const char c: out)
        lines += (c == '\n');
    EXPECT_EQ(lines, xnote::core::third_party().size() + 1);
    EXPECT_TRUE(out.starts_with(std::string("xnote v") + XNOTE_VERSION));
    for (const xnote::core::ThirdParty& code: xnote::core::third_party())
        EXPECT_NE(out.find(code.name), std::string::npos) << code.name;
}

TEST(Licenses, TheVendoredViewersAreListedWithTheirVersions) {
    std::ostringstream os;

    xnote::core::print_licenses(os);
    const std::string out = os.str();

    EXPECT_NE(out.find("PDF.js 6.5.438 (Apache-2.0)"), std::string::npos);
    EXPECT_NE(out.find("three.js 0.187.0 (MIT)"), std::string::npos);
    EXPECT_NE(out.find("Foxit"), std::string::npos);
    EXPECT_NE(out.find("Liberation"), std::string::npos);
}

TEST(Licenses, EveryEntryIsInTheNotices) {
    std::ifstream file(std::string(XNOTE_SOURCE_DIR) + "/THIRD_PARTY_NOTICES.md");
    std::ostringstream notices;

    ASSERT_TRUE(file.is_open());
    notices << file.rdbuf();
    const std::string out = notices.str();
    for (const xnote::core::ThirdParty& code: xnote::core::third_party())
        EXPECT_NE(out.find(code.url), std::string::npos) << code.name;
}
