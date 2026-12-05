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
##  @file Candidates.cpp

File Description:
##  Unit tests of the Windows backends: the chain, the loader absent (wine has no WebView2), the profile root
\**************************************************************/

#include <windows.h> // before libutils (its _unused macro breaks winioctl.h)

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/window/WebView2.hpp"
#include "xnote/window/Chromium.hpp"
#include "xnote/window/Window.hpp"
#include "xnote/window/Win32.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <string>
#include <vector>

TEST(Candidates, ChainIsWebviewAppBrowser) {
    const std::vector<xnote::window::Candidate> candidates = xnote::window::platform_candidates();

    ASSERT_EQ(candidates.size(), 3u);
    EXPECT_EQ(candidates[0].kind, xnote::window::Kind::Webview);
    EXPECT_EQ(candidates[0].name, "webview2");
    EXPECT_EQ(candidates[1].kind, xnote::window::Kind::App);
    EXPECT_EQ(candidates[1].name, "edge");
    EXPECT_EQ(candidates[2].kind, xnote::window::Kind::Browser);
    EXPECT_TRUE(candidates[2].available());
}

TEST(Candidates, NoLoaderMeansNoWebview2) {
    // The unit tests run next to no WebView2Loader.dll (wine has no runtime either): the fallback path
    EXPECT_FALSE(xnote::window::webview2_available());
    EXPECT_EQ(xnote::window::webview2_loader_symbol("CreateCoreWebView2EnvironmentWithOptions"), nullptr);
    EXPECT_FALSE(xnote::window::platform_candidates()[0].available());
}

TEST(Candidates, AutoFallsBackToTheBrowserWithoutWebview2) {
    const std::vector<xnote::window::Candidate> candidates = xnote::window::platform_candidates();

    if (candidates[1].available()) GTEST_SKIP() << "Edge is installed here";
    EXPECT_EQ(xnote::window::choose_window(xnote::window::Choice::Auto, {}, candidates)->name(), "browser");
}

TEST(Candidates, ForcedWebviewWithoutRuntimeThrows) {
    EXPECT_THROW((void)xnote::window::choose_window(xnote::window::Choice::Webview, {}, xnote::window::platform_candidates()), utils::exception::ErrorException);
}

TEST(Candidates, SensitiveNeverGetsABrowserOrEdge) {
    xnote::window::WindowOptions options;

    options.sensitive = true;
    for (const xnote::window::Candidate& candidate: xnote::window::platform_candidates()) {
        if (candidate.kind != xnote::window::Kind::App) continue;
        if (candidate.available()) EXPECT_EQ(candidate.make(options), nullptr); // Edge: a profile on disk
    }
    EXPECT_THROW((void)xnote::window::choose_window(xnote::window::Choice::Browser, options, xnote::window::platform_candidates()), utils::exception::ErrorException);
}

TEST(Candidates, WebView2WindowIsPrivateAndTracksClose) {
    xnote::window::WebView2Window window({});

    EXPECT_EQ(window.name(), "webview2");
    EXPECT_TRUE(window.tracksClose());
    EXPECT_FALSE(window.leavesTraces());
    EXPECT_FALSE(window.focus()); // not open
    window.close(); // no effect
    window.wait(); // returns at once
}

TEST(Candidates, WebView2OpenRefusesABadAddress) {
    xnote::window::WebView2Window window({});

    EXPECT_THROW(window.open("file:///C:/Windows/win.ini"), utils::exception::ErrorException);
    EXPECT_THROW(window.open("javascript:alert(1)"), utils::exception::ErrorException);
}

TEST(Candidates, WebView2OpenWithoutLoaderFailsCleanly) {
    xnote::window::WebView2Window window({});

    try {
        window.open("http://127.0.0.1:8080/");
        FAIL() << "open() must throw when the loader is not there";
    } catch (const utils::exception::ErrorException& error) {
        EXPECT_EQ(error.getCode(), static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::WindowOpenFailed));
    }
    EXPECT_FALSE(window.focus());
}

TEST(Candidates, ProfileRootRefusesASensitiveBase) {
    try {
        (void)xnote::window::profile_root(true);
        FAIL() << "a sensitive base must be refused";
    } catch (const utils::exception::ErrorException& error) {
        EXPECT_EQ(error.getCode(), static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::WindowProfileRefused));
    }
}

TEST(Candidates, ProfileRootIsTheTempFolder) {
    const std::filesystem::path root = xnote::window::profile_root(false);

    EXPECT_FALSE(root.empty());
    EXPECT_TRUE(std::filesystem::is_directory(root));
}
