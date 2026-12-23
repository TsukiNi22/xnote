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
##  @file Mime.cpp

File Description:
##  Unit tests of the Content-Type table of the web UI
\**************************************************************/

#include "xnote/ui/Mime.hpp"
#include <gtest/gtest.h>

/* ------------------------------- mime_of ------------------------------- */

TEST(Mime, WebTypes) {
    EXPECT_EQ(xnote::ui::mime_of("/index.html"), "text/html; charset=utf-8");
    EXPECT_EQ(xnote::ui::mime_of("/css/base.css"), "text/css; charset=utf-8");
    EXPECT_EQ(xnote::ui::mime_of("/js/core/base/00-ns.js"), "text/javascript; charset=utf-8");
    EXPECT_EQ(xnote::ui::mime_of("/demo/data.json"), "application/json");
    EXPECT_EQ(xnote::ui::mime_of("/icon.svg"), "image/svg+xml");
    EXPECT_EQ(xnote::ui::mime_of("/font.woff2"), "font/woff2");
    EXPECT_EQ(xnote::ui::mime_of("/pdf.worker.wasm"), "application/wasm");
}

TEST(Mime, ExtensionInAnyCase) {
    EXPECT_EQ(xnote::ui::mime_of("/Index.HTML"), "text/html; charset=utf-8");
    EXPECT_EQ(xnote::ui::mime_of("/logo.PNG"), "image/png");
}

TEST(Mime, LastExtensionOnly) {
    EXPECT_EQ(xnote::ui::mime_of("/a.min.js"), "text/javascript; charset=utf-8");
    EXPECT_EQ(xnote::ui::mime_of("/archive.tar.gz"), "application/octet-stream");
}

TEST(Mime, UnknownIsBinary) {
    EXPECT_EQ(xnote::ui::mime_of("/file.unknown"), "application/octet-stream");
    EXPECT_EQ(xnote::ui::mime_of("/noextension"), "application/octet-stream");
    EXPECT_EQ(xnote::ui::mime_of(""), "application/octet-stream");
    EXPECT_EQ(xnote::ui::mime_of("/dir.js/file"), "application/octet-stream"); // a dot of a folder is not an extension
}
