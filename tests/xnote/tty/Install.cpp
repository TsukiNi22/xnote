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
##  @file Install.cpp

File Description:
##  Tests of the terminal screens over the install services: the wizard, the discovery, the listing settings, the base shared with the web UI
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Targets.hpp"
#include "xnote/install/wizard/Wizard.hpp"
#include "xnote/install/FakeOpener.hpp"
#include "xnote/tty/FakeTerminal.hpp"
#include "xnote/tty/Tty.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <thread>
#include <memory>
#include <string>

using namespace std::chrono_literals;
using xnote::install::BaseCatalog;
using xnote::tty::Screen;
using xnote::tty::Tty;
using xnote::tty::WizardStep;

namespace fs = std::filesystem;

namespace {

const std::string DOWN = "\x1b[B";
const std::string ENTER = "\r";
const std::string ESC = "\x1b";
const std::string PASSPHRASE = "fake passphrase one";

class TtyInstall: public ::testing::Test {
    protected:
        tests::install::TempDir _root;
        tests::install::FakeOpener _opener;
        xnote::install::TargetsConfig _config;
        std::unique_ptr<xnote::install::Targets> _targets;
        std::unique_ptr<xnote::install::Wizard> _wizard;
        std::unique_ptr<BaseCatalog> _catalog;
        tests::tty::FakeTerminal _terminal;
        std::unique_ptr<Tty> _tty;
        xnote::tty::Services _services;

        void put(const fs::path& path, const std::string& text)
        {
            fs::create_directories(path.parent_path());
            std::ofstream(path, std::ios::binary) << text;
        }

        // The main app: an empty install, the binaries of both systems in the package
        void make(const bool mainRole, const bool withBase = false)
        {
            this->_config.program = this->_root.make("program");
            this->_config.home = this->_root.make("home");
            this->_config.data = this->_root.sub("data");
            this->_config.mountinfo = this->_root.sub("no-mountinfo");
            this->put(this->_root.sub("program/xnote"), "fake linux binary");
            this->put(this->_root.sub("program/payload/xnote.exe"), "fake windows binary");
            if (withBase) this->_opener.add(this->_root, "b-aaaaaaaaaaaa", "notebook", 1, "Cedar", PASSPHRASE);
            this->_targets = std::make_unique<xnote::install::Targets>(this->_opener, this->_config);
            this->_wizard = std::make_unique<xnote::install::Wizard>(this->_opener, *this->_targets);
            this->_catalog = std::make_unique<BaseCatalog>(this->_opener, std::vector<fs::path>{this->_root.path()}, mainRole);
            this->_services.catalog = this->_catalog.get();
            this->_services.wizard = this->_wizard.get();
            this->_services.targets = this->_targets.get();
            this->_services.mainRole = mainRole;
            this->_tty = std::make_unique<Tty>(this->_terminal, this->_services, xnote::tty::Config{});
        }

        std::string frame(void)
        {
            this->_tty->draw();
            return this->_tty->grid().plain();
        }

        void keys(const std::string& bytes) {this->_tty->feed(bytes);};

        void waitDone(void)
        {
            for (int i = 0; i < 300 && this->_tty->screen() == Screen::Wizard && this->frame().find("Installed in") == std::string::npos; i++) {
                this->_tty->tick();
                std::this_thread::sleep_for(20ms);
            }
        }
};

} // namespace

TEST_F(TtyInstall, TheMainAppStartsOnTheWizardWhenNothingIsInstalled) {
    this->make(true);
    EXPECT_EQ(this->_tty->screen(), Screen::Wizard);
    EXPECT_NE(this->frame().find("Where to install"), std::string::npos);
    EXPECT_NE(this->frame().find(fs::temp_directory_path().filename().string()), std::string::npos) << this->frame(); // a proposed folder (a long path is cut at the end of its row, whichever the system)
}

TEST_F(TtyInstall, TheWizardInstallsAnOpenBaseOnAChosenFolder) {
    this->make(true);
    this->keys(ENTER); // the first folder (~/xnote)
    EXPECT_NE(this->frame().find("For which system"), std::string::npos);
    EXPECT_NE(this->frame().find("Linux and Windows"), std::string::npos);
    this->keys(ENTER); // both
    EXPECT_NE(this->frame().find("Mode"), std::string::npos);
    this->keys(ENTER); // Notebook: always Open, the protection is not asked
    EXPECT_NE(this->frame().find("Name"), std::string::npos);
    this->keys("Trip notes");
    this->keys(ENTER);
    EXPECT_NE(this->frame().find("Summary"), std::string::npos);
    EXPECT_NE(this->frame().find("Trip notes"), std::string::npos);
    EXPECT_FALSE(fs::exists(this->_config.home / "xnote")); // nothing written before the end
    this->keys(ENTER);
    this->waitDone();
    EXPECT_NE(this->frame().find("Installed in"), std::string::npos);
    EXPECT_TRUE(fs::is_regular_file(this->_config.home / "xnote" / "xnote"));
    EXPECT_TRUE(fs::is_regular_file(this->_config.home / "xnote" / "xnote.exe"));
    EXPECT_TRUE(fs::is_directory(this->_config.home / "xnote" / "bases"));
}

TEST_F(TtyInstall, ARestrictedBaseAsksTheSamePassphraseTwiceAndShowsNothingOfIt) {
    this->make(true);
    this->keys(ENTER);
    this->keys(DOWN + ENTER); // Linux only
    this->keys(DOWN + DOWN + ENTER); // Vault: encrypted at least, no protection to choose
    this->keys("Vault example");
    this->keys(ENTER);
    EXPECT_NE(this->frame().find("Passphrase"), std::string::npos);
    this->keys("short");
    this->keys(ENTER);
    EXPECT_NE(this->frame().find("At least 8"), std::string::npos); // refused: too short
    this->keys(PASSPHRASE);
    EXPECT_EQ(this->frame().find(PASSPHRASE), std::string::npos); // dots only
    this->keys(ENTER);
    EXPECT_NE(this->frame().find("Again"), std::string::npos);
    this->keys("another passphrase");
    this->keys(ENTER);
    EXPECT_NE(this->frame().find("differ"), std::string::npos); // both are asked again
    EXPECT_NE(this->frame().find("Passphrase"), std::string::npos);
    this->keys(PASSPHRASE);
    this->keys(ENTER);
    this->keys(PASSPHRASE);
    this->keys(ENTER);
    EXPECT_NE(this->frame().find("Summary"), std::string::npos) << this->frame();
    this->keys(ENTER);
    this->waitDone();
    EXPECT_NE(this->frame().find("Installed in"), std::string::npos) << this->frame();
    EXPECT_FALSE(fs::exists(this->_config.home / "xnote" / "xnote.exe")); // Linux only was asked
    EXPECT_EQ(this->frame().find(PASSPHRASE), std::string::npos);
}

TEST_F(TtyInstall, EscStepsBackAndTheFirstStepLeavesTheWizard) {
    this->make(true);
    this->keys(ENTER);
    this->keys(ESC); // back to the targets
    EXPECT_EQ(this->_tty->screen(), Screen::Wizard);
    EXPECT_NE(this->frame().find("Where to install"), std::string::npos);
    this->keys(ESC);
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
    EXPECT_FALSE(fs::exists(this->_config.home / "xnote"));
}

TEST_F(TtyInstall, OnlyAProfilerChoosesItsProtection) {
    this->make(true);
    this->keys(ENTER + ENTER + DOWN + ENTER); // Profiler
    EXPECT_NE(this->frame().find("Protection"), std::string::npos);
    EXPECT_NE(this->frame().find("with a passphrase"), std::string::npos);
    this->keys(ESC); // back to the modes
    EXPECT_NE(this->frame().find("Mode"), std::string::npos);
}

TEST_F(TtyInstall, ANameIsRequired) {
    this->make(true);
    this->keys(ENTER + ENTER + ENTER + ENTER);
    this->keys(ENTER); // no name
    EXPECT_NE(this->frame().find("Give the base a name"), std::string::npos);
}

TEST_F(TtyInstall, TheWizardIsNotOfferedOutsideTheMainApp) {
    this->make(false, true);
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
    this->keys("w");
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
}

TEST_F(TtyInstall, TheMainAppOpensTheWizardFromTheListWithW) {
    this->make(true, true);
    EXPECT_EQ(this->_tty->screen(), Screen::Picker); // a base is listed: the list first
    this->keys("w");
    EXPECT_EQ(this->_tty->screen(), Screen::Wizard);
}

TEST_F(TtyInstall, TheDiscoveryAddsTheBasesOfAFolder) {
    tests::install::TempDir elsewhere;

    this->make(false, true);
    this->_opener.add(elsewhere, "b-bbbbbbbbbbbb", "notebook", 1, "Birch", PASSPHRASE);
    this->keys("d");
    EXPECT_EQ(this->_tty->screen(), Screen::Prompt);
    EXPECT_NE(this->frame().find("Folder to scan"), std::string::npos);
    this->keys(elsewhere.path().string());
    this->keys(ENTER);
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
    EXPECT_NE(this->frame().find("Birch"), std::string::npos);
    EXPECT_NE(this->frame().find("1 bases found"), std::string::npos);
}

TEST_F(TtyInstall, TheDiscoveryCanBeCancelled) {
    this->make(false, true);
    this->keys("d");
    this->keys("somewhere");
    this->keys(ESC);
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
}

/* ---------- settings of a base ---------- */

TEST_F(TtyInstall, AnUnlockedEncryptedBaseIsRenamedFromTheSettings) {
    this->make(false, true);
    this->keys(ENTER); // Cedar
    this->keys(PASSPHRASE);
    this->keys(ENTER);
    ASSERT_EQ(this->_tty->screen(), Screen::Pages);
    this->keys("s");
    EXPECT_NE(this->frame().find("Listing name"), std::string::npos);
    this->keys(DOWN + DOWN + DOWN + ENTER); // the listing name
    EXPECT_EQ(this->_tty->screen(), Screen::Prompt);
    for (int i = 0; i < 10; i++) this->keys(std::string("\x7f")); // the old name out
    this->keys("Badger");
    this->keys(ENTER);
    EXPECT_EQ(this->_tty->screen(), Screen::Settings);
    EXPECT_NE(this->frame().find("Saved"), std::string::npos);
    EXPECT_EQ(this->_catalog->find("b-aaaaaaaaaaaa").alias, "Badger");
}

TEST_F(TtyInstall, TheFailureLimitIsChangedAndABadNumberRefused) {
    this->make(false, true);
    this->keys(ENTER);
    this->keys(PASSPHRASE);
    this->keys(ENTER);
    this->keys("s");
    this->keys(DOWN + DOWN + DOWN + DOWN + DOWN + ENTER);
    EXPECT_EQ(this->_tty->screen(), Screen::Prompt);
    for (int i = 0; i < 4; i++) this->keys(std::string("\x7f"));
    this->keys("99");
    this->keys(ENTER);
    EXPECT_EQ(this->_tty->screen(), Screen::Prompt); // 0 to 50
    EXPECT_NE(this->frame().find("0 to 50"), std::string::npos);
    for (int i = 0; i < 4; i++) this->keys(std::string("\x7f"));
    this->keys("7");
    this->keys(ENTER);
    EXPECT_EQ(this->_tty->screen(), Screen::Settings);
    EXPECT_EQ(this->_catalog->find("b-aaaaaaaaaaaa").maxFailures, 7);
}

TEST_F(TtyInstall, TheMainAppShowsNoSettingOfABaseAndSaysWhere) {
    this->make(true);
    this->_opener.add(this->_root, "plain", "notebook", 0, "Notes");
    this->keys(ESC); // leave the wizard that the empty list opened
    this->keys("r");
    this->keys(ENTER); // the Open base
    ASSERT_EQ(this->_tty->screen(), Screen::Pages);
    this->keys("s");
    EXPECT_NE(this->frame().find("its own copy of xnote"), std::string::npos);
    EXPECT_EQ(this->frame().find("Failure limit"), std::string::npos);
}

/* ---------- the base shared with the web UI ---------- */

TEST_F(TtyInstall, ABaseUnlockedByTheWebUiIsJoinedNotAskedAgain) {
    this->make(false, true);
    xnote::tty::Held held;
    const xnote::crypto::SecureBuffer pass = tests::install::secret(PASSPHRASE);
    const xnote::install::UnlockOutcome outcome = this->_catalog->unlock("b-aaaaaaaaaaaa", pass, false); // the web route does this

    ASSERT_EQ(outcome.status, xnote::install::UnlockStatus::Opened);
    held.info.id = outcome.opened.entry.id;
    held.info.alias = outcome.opened.entry.alias;
    held.info.mode = outcome.opened.entry.mode;
    held.info.level = outcome.opened.entry.level;
    held.store = outcome.opened.store;
    this->_services.shared = [held](const std::string& id) -> std::optional<xnote::tty::Held> {
        if (id != held.info.id) return std::nullopt;
        return held;
    };
    this->_tty = std::make_unique<Tty>(this->_terminal, this->_services, xnote::tty::Config{});
    EXPECT_NE(this->frame().find("UNLOCKED"), std::string::npos);
    this->keys(ENTER);
    EXPECT_EQ(this->_tty->screen(), Screen::Pages); // no passphrase asked
    EXPECT_EQ(this->_tty->current(), "b-aaaaaaaaaaaa");
    EXPECT_NE(this->frame().find("Pages"), std::string::npos);
}

TEST_F(TtyInstall, WithoutTheRegistryAnUnlockedElsewhereBaseIsSaid) {
    this->make(false, true);
    const xnote::crypto::SecureBuffer pass = tests::install::secret(PASSPHRASE);

    ASSERT_EQ(this->_catalog->unlock("b-aaaaaaaaaaaa", pass, false).status, xnote::install::UnlockStatus::Opened);
    this->_tty = std::make_unique<Tty>(this->_terminal, this->_services, xnote::tty::Config{});
    this->keys(ENTER);
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
    EXPECT_NE(this->frame().find("another window"), std::string::npos);
}
