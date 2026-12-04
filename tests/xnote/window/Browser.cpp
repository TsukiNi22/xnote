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
##  @file Browser.cpp

File Description:
##  Unit tests of the browser window: the address check and the opener
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/window/Browser.hpp"
#include "xnote/window/OpenUrl.hpp"
#include <gtest/gtest.h>
#include <string>
#include <vector>

/* ------------------------------- valid_url ------------------------------- */

TEST(Browser, ValidUrls) {
    EXPECT_TRUE(xnote::window::valid_url("http://127.0.0.1:8080/"));
    EXPECT_TRUE(xnote::window::valid_url("https://localhost/launch?ticket=abc-DEF_123.~"));
    EXPECT_TRUE(xnote::window::valid_url("http://[::1]:9000/#/pages"));
    EXPECT_TRUE(xnote::window::valid_url("http://127.0.0.1:1/a%20b"));
}

TEST(Browser, InvalidUrls) {
    for (const char* url: {"", "127.0.0.1:8080", "ftp://host/", "file:///etc/passwd", "javascript:alert(1)", "http://", "https:///path", "HTTP:/host",
                           "http://host/ with space", "http://host/\"quote", "http://host/<tag>", "http://host/\nline", "http://host/'x", "http://host/`x", "http://host/|x",
                           "-e http://host", "http://host/\\x"})
        EXPECT_FALSE(xnote::window::valid_url(url)) << url;
    EXPECT_FALSE(xnote::window::valid_url(std::string("http://host/\0x", 14))); // a null byte
    EXPECT_FALSE(xnote::window::valid_url("http://host/" + std::string(2100, 'a'))); // too long
}

/* ------------------------------- Browser ------------------------------- */

TEST(Browser, OpensWithTheOpener) {
    std::vector<std::string> opened;
    xnote::window::Browser browser([&opened](const std::string& url) {opened.push_back(url);});

    browser.open("http://127.0.0.1:5000/?t=1");
    ASSERT_EQ(opened.size(), 1u);
    EXPECT_EQ(opened[0], "http://127.0.0.1:5000/?t=1");
}

TEST(Browser, RefusesAnInvalidUrlBeforeTheOpener) {
    std::vector<std::string> opened;
    xnote::window::Browser browser([&opened](const std::string& url) {opened.push_back(url);});
    const utils::exception::InternalCode code = static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::WindowInvalidUrl);

    try {
        browser.open("file:///etc/passwd");
        FAIL() << "no exception";
    } catch (const utils::exception::IException& e) {
        EXPECT_EQ(e.getCode(), code);
    }
    EXPECT_TRUE(opened.empty());
}

TEST(Browser, OpenerErrorIsKept) {
    xnote::window::Browser browser([](const std::string&) {
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowOpenFailed, "fake");
    });
    const utils::exception::InternalCode code = static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::WindowOpenFailed);

    try {
        browser.open("http://127.0.0.1:5000/");
        FAIL() << "no exception";
    } catch (const utils::exception::IException& e) {
        EXPECT_EQ(e.getCode(), code);
    }
}

TEST(Browser, DoesNotTrackTheWindow) {
    xnote::window::Browser browser([](const std::string&) {});

    EXPECT_FALSE(browser.tracksClose());
    EXPECT_EQ(browser.name(), "browser");
    browser.wait(); // returns at once
    browser.close(); // nothing to close
}
