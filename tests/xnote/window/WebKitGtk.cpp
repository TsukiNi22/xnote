/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file WebKitGtk.cpp

File Description:
##  Unit tests of the WebKitGTK window that need no display: the origin rules and the loader with missing libraries
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/window/WebKitGtk.hpp"
#include <gtest/gtest.h>
#include <string>
#include <vector>

TEST(WebKitGtk, OriginOfAnAddress) {
    EXPECT_EQ(xnote::window::origin_of("http://127.0.0.1:5000/?ticket=a"), "http://127.0.0.1:5000");
    EXPECT_EQ(xnote::window::origin_of("http://127.0.0.1:5000"), "http://127.0.0.1:5000");
    EXPECT_EQ(xnote::window::origin_of("https://example.org#top"), "https://example.org");
    EXPECT_EQ(xnote::window::origin_of("http:///path"), "");
    EXPECT_EQ(xnote::window::origin_of("not an address"), "");
}

TEST(WebKitGtk, OnlyTheOriginIsShown) {
    const std::string origin = "http://127.0.0.1:5000";

    EXPECT_TRUE(xnote::window::same_origin(origin, "http://127.0.0.1:5000"));
    EXPECT_TRUE(xnote::window::same_origin(origin, "http://127.0.0.1:5000/"));
    EXPECT_TRUE(xnote::window::same_origin(origin, "http://127.0.0.1:5000/pages?x=1#a"));
    EXPECT_TRUE(xnote::window::same_origin(origin, "http://127.0.0.1:5000?x=1"));
    EXPECT_TRUE(xnote::window::same_origin(origin, "about:blank"));
    EXPECT_FALSE(xnote::window::same_origin(origin, "http://127.0.0.1:50001/")); // another port that starts the same
    EXPECT_FALSE(xnote::window::same_origin(origin, "http://127.0.0.1:5000.example.org/"));
    EXPECT_FALSE(xnote::window::same_origin(origin, "http://127.0.0.1:5000@example.org/"));
    EXPECT_FALSE(xnote::window::same_origin(origin, "https://127.0.0.1:5000/"));
    EXPECT_FALSE(xnote::window::same_origin(origin, "file:///etc/passwd"));
    EXPECT_FALSE(xnote::window::same_origin(origin, ""));
    EXPECT_FALSE(xnote::window::same_origin("", "http://127.0.0.1:5000/"));
}

TEST(WebKitGtk, DefaultLibrariesAreGtk4ThenGtk3) {
    const std::vector<xnote::window::GtkLibraries> libraries = xnote::window::default_gtk_libraries();

    ASSERT_EQ(libraries.size(), 2u);
    EXPECT_TRUE(libraries[0].gtk4);
    EXPECT_EQ(libraries[0].webkit, "libwebkitgtk-6.0.so.4");
    EXPECT_FALSE(libraries[1].gtk4);
    EXPECT_EQ(libraries[1].webkit, "libwebkit2gtk-4.1.so.0");
}

TEST(WebKitGtk, MissingLibrariesGiveNoBackend) {
    const std::vector<xnote::window::GtkLibraries> missing = {
        {true, "libxnote-test-missing-webkit.so.1", "libxnote-test-missing-gtk.so.1", "libgobject-2.0.so.0", "libglib-2.0.so.0"},
        {false, "libxnote-test-missing-webkit.so.2", "libxnote-test-missing-gtk.so.2", "libgobject-2.0.so.0", "libglib-2.0.so.0"},
    };

    EXPECT_THROW(xnote::window::WebKitGtk(xnote::window::WindowOptions{}, missing), utils::exception::ErrorException); // no backend: the chain goes on
    EXPECT_THROW(xnote::window::WebKitGtk(xnote::window::WindowOptions{}, {}), utils::exception::ErrorException); // nothing to try
}
