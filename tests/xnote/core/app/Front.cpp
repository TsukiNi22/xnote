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
##  @file Front.cpp

File Description:
##  Tests of the window choice from the role: the sensitive flag, the kind of window, the front-end of the run
\**************************************************************/

#include "xnote/install/InstallType.hpp"
#include "xnote/core/app/Front.hpp"
#include <gtest/gtest.h>
#include <vector>

using xnote::install::AppRole;
using xnote::core::Front;
using xnote::core::Role;

static xnote::install::BaseEntry plain(void)
{
    xnote::install::BaseEntry entry;

    entry.id = "open-example";
    entry.mode = "notebook";
    return entry;
}

static xnote::install::BaseEntry sealed(const int level)
{
    xnote::install::BaseEntry entry = plain();

    entry.kind = "sealed";
    entry.level = level;
    entry.locked = true;
    return entry;
}

/* ---------- the sensitive flag ---------- */

TEST(WindowSensitive, TheMainAppOpensOpenBasesSoTheBrowserIsAllowed) {
    EXPECT_FALSE(xnote::core::window_sensitive(AppRole::Main, {}, false, false));
    EXPECT_FALSE(xnote::core::window_sensitive(AppRole::Main, {sealed(3)}, false, false)); // listed refused, never opened
}

TEST(WindowSensitive, TheServerHasNoWindowSoItIsTheStrictAnswer) {
    EXPECT_TRUE(xnote::core::window_sensitive(AppRole::Serve, {plain()}, false, true));
}

TEST(WindowSensitive, ALauncherOfOpenBasesOnlyAllowsTheBrowser) {
    EXPECT_FALSE(xnote::core::window_sensitive(AppRole::Launcher, {plain(), plain()}, false, false));
    EXPECT_FALSE(xnote::core::window_sensitive(AppRole::Launcher, {}, false, true)); // the plain base of the command line, held open
}

TEST(WindowSensitive, ALauncherWithAnEncryptedOrSensitiveBaseRefusesIt) {
    EXPECT_TRUE(xnote::core::window_sensitive(AppRole::Launcher, {plain(), sealed(1)}, false, false));
    EXPECT_TRUE(xnote::core::window_sensitive(AppRole::Launcher, {sealed(3)}, false, false));
    xnote::install::BaseEntry sensitive = plain();

    sensitive.level = XNOTE_LEVEL_SENSITIVE; // not encrypted, still sensitive
    EXPECT_TRUE(xnote::core::window_sensitive(AppRole::Launcher, {sensitive}, false, false));
}

TEST(WindowSensitive, ABaseThatCannotBeReadCountsAsSensitive) {
    xnote::install::BaseEntry unknown = plain();

    unknown.mode.clear();
    EXPECT_TRUE(xnote::core::window_sensitive(AppRole::Launcher, {unknown}, false, false));
}

TEST(WindowSensitive, ASealedBaseOfTheCommandLineRefusesIt) {
    EXPECT_TRUE(xnote::core::window_sensitive(AppRole::Launcher, {}, true, false));
}

TEST(WindowSensitive, AnEmptyInstallMayCreateASealedBaseSoItRefusesIt) {
    EXPECT_TRUE(xnote::core::window_sensitive(AppRole::Launcher, {}, false, false));
}

/* ---------- the kind ---------- */

TEST(WindowKind, TheBackendNamesMapToTheKindOfTheSession) {
    EXPECT_EQ(xnote::core::window_kind("webkitgtk-6.0"), "webview");
    EXPECT_EQ(xnote::core::window_kind("webkitgtk-4.1"), "webview");
    EXPECT_EQ(xnote::core::window_kind("webview2"), "webview");
    EXPECT_EQ(xnote::core::window_kind("chromium"), "app");
    EXPECT_EQ(xnote::core::window_kind("edge"), "app");
    EXPECT_EQ(xnote::core::window_kind("browser"), "browser");
    EXPECT_EQ(xnote::core::window_kind(""), "none");
}

/* ---------- the front-end ---------- */

TEST(PickFront, TheTerminalIsAskedForWithTty) {
    EXPECT_EQ(xnote::core::pick_front(Role::Tty, false, "auto", true, false), Front::Terminal);
    EXPECT_EQ(xnote::core::pick_front(Role::Tty, true, "browser", true, true), Front::Terminal);
}

TEST(PickFront, TheServerAndTheNoWindowAskedPrintTheAddress) {
    EXPECT_EQ(xnote::core::pick_front(Role::Serve, false, "auto", true, true), Front::Address);
    EXPECT_EQ(xnote::core::pick_front(Role::App, true, "auto", true, true), Front::Address);
    EXPECT_EQ(xnote::core::pick_front(Role::App, false, "none", false, true), Front::Address); // asked: no terminal behind it
}

TEST(PickFront, AWindowWhenABackendIsThere) {
    EXPECT_EQ(xnote::core::pick_front(Role::App, false, "auto", true, true), Front::Window);
    EXPECT_EQ(xnote::core::pick_front(Role::App, false, "webview", true, false), Front::Window);
}

TEST(PickFront, WithoutABackendTheTerminalWhenThereIsOne) {
    EXPECT_EQ(xnote::core::pick_front(Role::App, false, "auto", false, true), Front::Terminal);
}

TEST(PickFront, WithoutABackendNorATerminalTheAddress) {
    EXPECT_EQ(xnote::core::pick_front(Role::App, false, "auto", false, false), Front::Address);
}
