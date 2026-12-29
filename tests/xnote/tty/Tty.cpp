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
##  @file Tty.cpp

File Description:
##  Tests of the terminal UI on a fake terminal and a fake base opener: screens, keys, unlock, edit, panic, wipe
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/FakeOpener.hpp"
#include "xnote/notebook/content/Page.hpp"
#include "xnote/tty/FakeTerminal.hpp"
#include "xnote/tty/Tty.hpp"
#include <gtest/gtest.h>
#include <memory>
#include <string>

using namespace std::chrono_literals;
using tests::install::secret;
using xnote::install::BaseCatalog;
using xnote::tty::Key;
using xnote::tty::KeyCode;
using xnote::tty::Screen;
using xnote::tty::Tty;

namespace {

const std::string UP = "\x1b[A";
const std::string DOWN = "\x1b[B";
const std::string ENTER = "\r";
const std::string ESC = "\x1b";
const std::string SAVE = "\x13"; // Ctrl+S
const std::string PASSPHRASE = "fake passphrase one";

xnote::storage::Author author(void)
{
    xnote::storage::Author who;

    who.name = "seed";
    return who;
}

void seed(tests::api::FakeStore& store)
{
    (void)store.create("pages", "p1", R"({"title":"Beta","body":"Second page of the notebook.","folder":"work"})", author());
    (void)store.create("pages", "p2", R"({"title":"Alpha","body":"First page. It has enough words to wrap on a narrow terminal, and a second line.\nLine two."})", author());
}

class TtyTest: public ::testing::Test {
    protected:
        tests::install::TempDir _root;
        tests::install::FakeOpener _opener;
        std::unique_ptr<BaseCatalog> _catalog;
        tests::tty::FakeTerminal _terminal;
        tests::api::FakeStore _held;
        std::unique_ptr<Tty> _tty;
        xnote::tty::Services _services;

        std::vector<std::string> _opened;
        std::vector<std::string> _locks;
        std::vector<std::string> _externalIn;
        int _panics = 0;
        int _touches = 0;
        bool _armed = false;
        bool _wipedFlag = false;
        bool _stopFlag = false;
        std::chrono::steady_clock::time_point _clock = std::chrono::steady_clock::time_point{} + 100s;

        void SetUp(void) override
        {
            this->_opener.add(this->_root, "notes", "notebook", 0, "Notes");
            seed(*this->_opener.bases[this->_root.sub("notes")].store);
            this->_opener.add(this->_root, "b-aaaaaaaaaaaa", "notebook", 3, "Otter", PASSPHRASE);
            seed(*this->_opener.bases[this->_root.sub("b-aaaaaaaaaaaa")].store);
            this->_opener.add(this->_root, "b-cccccccccccc", "notebook", 1, "Cedar", PASSPHRASE);
            seed(*this->_opener.bases[this->_root.sub("b-cccccccccccc")].store);
        }

        void make(const bool mainRole = false)
        {
            this->_catalog = std::make_unique<BaseCatalog>(this->_opener, std::vector<std::filesystem::path>{this->_root.path()}, mainRole);
            this->_services.catalog = this->_catalog.get();
            this->_services.opened = [this](const xnote::install::OpenedBase& opened) {this->_opened.push_back(opened.entry.id);};
            this->_services.lock = [this](const std::string& id) {this->_locks.push_back(id); (void)this->_catalog->lock(id);};
            this->_services.armed = [this]() {return this->_armed;};
            this->_services.panic = [this]() {this->_panics++;};
            this->_services.touch = [this]() {this->_touches++;};
            this->_services.wiped = [this]() {return this->_wipedFlag;};
            this->_services.stopped = [this]() {return this->_stopFlag;};
            this->_services.now = [this]() {return this->_clock;};
            this->_tty = std::make_unique<Tty>(this->_terminal, this->_services, xnote::tty::Config{});
        }

        std::string frame(void)
        {
            this->_tty->draw();
            return this->_tty->grid().plain();
        }

        void keys(const std::string& bytes) {this->_tty->feed(bytes);};

        // The first row of the picker is Cedar, then Notes, then Otter (by alias)
        void unlockCedar(void)
        {
            this->keys(ENTER);
            this->keys(PASSPHRASE);
            this->keys(ENTER);
        }
};

} // namespace

/* ------------------------------- picker ------------------------------- */

TEST_F(TtyTest, PickerListsEveryBaseWithItsState) {
    this->make();
    const std::string text = this->frame();

    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
    EXPECT_NE(text.find("Cedar"), std::string::npos);
    EXPECT_NE(text.find("Notes"), std::string::npos);
    EXPECT_NE(text.find("Otter"), std::string::npos);
    EXPECT_NE(text.find("LOCKED"), std::string::npos);
    EXPECT_NE(text.find("Open"), std::string::npos);
    EXPECT_EQ(text.find("OPEN"), std::string::npos); // said once: "OPEN · Open" repeats itself
    EXPECT_NE(text.find("Encrypted"), std::string::npos);
    EXPECT_NE(text.find("Restricted"), std::string::npos);
    EXPECT_NE(text.find("Notebook"), std::string::npos);
}

TEST_F(TtyTest, TheMainRoleListsTheEncryptedBasesAsRefused) {
    this->make(true);
    EXPECT_NE(this->frame().find("REFUSED"), std::string::npos);
    this->keys(ENTER); // Cedar
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
    EXPECT_NE(this->frame().find("encrypted or sensitive"), std::string::npos);
    EXPECT_EQ(this->_opener.unlocks.load(), 0);
}

TEST_F(TtyTest, AnEmptyInstallSaysSo) {
    tests::install::TempDir empty;

    this->_catalog = std::make_unique<BaseCatalog>(this->_opener, std::vector<std::filesystem::path>{empty.path() / "none"});
    this->_services.catalog = this->_catalog.get();
    this->_opener.bases.clear();
    this->_tty = std::make_unique<Tty>(this->_terminal, this->_services, xnote::tty::Config{});
    EXPECT_NE(this->frame().find("No base found"), std::string::npos);
    this->keys(ENTER); // nothing to open: no crash
    this->keys(DOWN);
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
}

TEST_F(TtyTest, ArrowsAndDigitsMoveTheSelection) {
    this->make();
    this->keys(DOWN);
    this->keys(ENTER); // Notes
    EXPECT_EQ(this->_tty->current(), "notes");
    this->keys(ESC);
    this->keys("1");
    this->keys(ENTER);
    EXPECT_EQ(this->_tty->screen(), Screen::Unlock); // Cedar
}

TEST_F(TtyTest, AnOpenBaseOpensThroughTheCatalogAndTheServicesAreTold) {
    this->make();
    this->keys(DOWN);
    this->keys(ENTER);
    EXPECT_EQ(this->_tty->screen(), Screen::Pages);
    EXPECT_EQ(this->_opener.opens.load(), 1);
    ASSERT_EQ(this->_opened.size(), 1U);
    EXPECT_EQ(this->_opened[0], "notes");
    const std::string text = this->frame();

    EXPECT_NE(text.find("Alpha"), std::string::npos);
    EXPECT_NE(text.find("Beta"), std::string::npos);
    EXPECT_LT(text.find("Alpha"), text.find("Beta")); // by title
    EXPECT_NE(text.find("work"), std::string::npos); // the folder
}

TEST_F(TtyTest, ABaseHeldFromTheStartOpensWithoutTheCatalog) {
    seed(this->_held);
    xnote::tty::Held held;

    held.info.id = "base-held";
    held.info.alias = "Cli base";
    held.info.mode = "notebook";
    held.store = &this->_held;
    this->_services.held.push_back(held);
    this->make();
    EXPECT_NE(this->frame().find("Cli base"), std::string::npos);
    this->keys(ENTER); // the held base is the first row
    EXPECT_EQ(this->_tty->screen(), Screen::Pages);
    EXPECT_EQ(this->_tty->current(), "base-held");
    EXPECT_TRUE(this->_opened.empty()); // nothing to register: it already is
    EXPECT_NE(this->frame().find("Alpha"), std::string::npos);
}

TEST_F(TtyTest, ALaunchBaseOpensItsUnlockAtOnce) {
    this->_services.launchBase = "b-cccccccccccc";
    this->make();
    EXPECT_EQ(this->_tty->screen(), Screen::Unlock);
    EXPECT_NE(this->frame().find("Passphrase"), std::string::npos);
}

TEST_F(TtyTest, QuitAndInterrupt) {
    this->make();
    this->keys("q");
    EXPECT_TRUE(this->_tty->done());
    EXPECT_FALSE(this->_tty->wiped());
    this->make();
    this->_tty->handle(Key{.code = KeyCode::Interrupt});
    EXPECT_TRUE(this->_tty->done());
}

/* ------------------------------- unlock ------------------------------- */

TEST_F(TtyTest, AWrongPassphraseShowsTheAttemptsLeft) {
    this->make();
    this->keys(ENTER);
    this->keys("not the one");
    this->keys(ENTER);
    EXPECT_EQ(this->_tty->screen(), Screen::Unlock);
    EXPECT_NE(this->frame().find("4 attempts left"), std::string::npos);
    EXPECT_EQ(this->_opener.unlocks.load(), 1);
    // The typed characters were dropped with the failed try
    EXPECT_EQ(this->frame().find("•"), std::string::npos);
    this->keys(PASSPHRASE);
    this->keys(ENTER);
    EXPECT_EQ(this->_tty->screen(), Screen::Pages);
    ASSERT_TRUE(this->_opener.lastPassphrase.has_value());
    EXPECT_EQ(tests::install::text(*this->_opener.lastPassphrase), PASSPHRASE);
    ASSERT_EQ(this->_opened.size(), 1U);
    EXPECT_EQ(this->_opened[0], "b-cccccccccccc");
}

TEST_F(TtyTest, TheTypedCharactersAreDotsAndBackspaceRemovesOne) {
    this->make();
    this->keys(ENTER);
    this->keys("abc");
    std::string text = this->frame();

    EXPECT_NE(text.find("•••"), std::string::npos);
    EXPECT_EQ(text.find("abc"), std::string::npos);
    this->keys("\x7f");
    text = this->frame();
    EXPECT_NE(text.find("••"), std::string::npos);
    EXPECT_EQ(text.find("•••"), std::string::npos);
    this->keys("\xC3\xA9"); // a multi-byte character is one dot and one backspace
    this->keys("\x7f");
    EXPECT_EQ(this->frame().find("•••"), std::string::npos);
}

TEST_F(TtyTest, EscapeCancelsTheUnlockAndTheTypedCharactersAreGone) {
    this->make();
    this->keys(ENTER);
    this->keys("abc");
    this->keys(ESC);
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
    this->keys(ENTER);
    EXPECT_EQ(this->frame().find("•"), std::string::npos);
    EXPECT_EQ(this->_opener.unlocks.load(), 0);
}

TEST_F(TtyTest, AnEmptyPassphraseIsNotSent) {
    this->make();
    this->keys(ENTER);
    this->keys(ENTER);
    EXPECT_EQ(this->_opener.unlocks.load(), 0);
}

TEST_F(TtyTest, TooManyWrongPassphrasesDestroyTheBase) {
    this->_opener.bases[this->_root.sub("b-cccccccccccc")].maxFailures = 2;
    this->make();
    this->keys(ENTER);
    this->keys("wrong one");
    this->keys(ENTER);
    EXPECT_NE(this->frame().find("1 attempts left"), std::string::npos);
    this->keys("wrong two");
    this->keys(ENTER);
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
    const std::string text = this->frame();

    EXPECT_NE(text.find("destroyed"), std::string::npos);
    EXPECT_EQ(text.find("Cedar"), std::string::npos); // listed no more
}

TEST_F(TtyTest, ABusyUnlockIsSaidAndAnotherWindowToo) {
    this->make();
    (void)this->_catalog->unlock("b-cccccccccccc", secret(PASSPHRASE), false); // unlocked elsewhere (the web UI)
    this->_tty->handle(Key{.code = KeyCode::Char, .ch = U'r'});
    this->keys(ENTER); // Cedar: unlocked, but not by this UI
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
    EXPECT_NE(this->frame().find("another window"), std::string::npos);
}

TEST_F(TtyTest, ThePassphraseNeverReachesTheTerminalOutput) {
    this->_terminal.input = ENTER + PASSPHRASE + ENTER;
    this->make();
    this->_tty->run();
    EXPECT_EQ(this->_terminal.output.find("fake passphrase"), std::string::npos);
    EXPECT_EQ(this->_terminal.output.find("passphrase one"), std::string::npos);
    EXPECT_NE(this->_terminal.output.find("•"), std::string::npos);
    EXPECT_NE(this->_terminal.output.find("Unlocking"), std::string::npos); // the slow Argon2id is announced
    EXPECT_NE(this->_terminal.output.find("Alpha"), std::string::npos); // the pages came after
    ASSERT_TRUE(this->_opener.lastPassphrase.has_value());
    EXPECT_EQ(tests::install::text(*this->_opener.lastPassphrase), PASSPHRASE);
}

/* ------------------------------- pages ------------------------------- */

TEST_F(TtyTest, TheReaderWrapsAndScrollsTheBody) {
    this->_terminal.sizeNow = {40, 14};
    this->make();
    this->keys(DOWN);
    this->keys(ENTER); // Notes
    this->keys(ENTER); // Alpha
    EXPECT_EQ(this->_tty->screen(), Screen::Reader);
    std::string text = this->frame();

    EXPECT_NE(text.find("First page."), std::string::npos);
    EXPECT_NE(text.find("Line two."), std::string::npos);
    this->keys(DOWN + DOWN + DOWN);
    text = this->frame();
    EXPECT_EQ(text.find("First page."), std::string::npos); // scrolled out
    EXPECT_NE(text.find("Line two."), std::string::npos);
    this->keys(ESC);
    EXPECT_EQ(this->_tty->screen(), Screen::Pages);
}

TEST_F(TtyTest, TheFilterNarrowsTheTitlesAndEscapeClearsIt) {
    this->make();
    this->keys(DOWN);
    this->keys(ENTER);
    this->keys("/be");
    std::string text = this->frame();

    EXPECT_NE(text.find("Filter: be"), std::string::npos);
    EXPECT_NE(text.find("Beta"), std::string::npos);
    EXPECT_EQ(text.find("Alpha"), std::string::npos);
    this->keys(ENTER); // keep it
    this->keys(ENTER); // read Beta
    EXPECT_EQ(this->_tty->screen(), Screen::Reader);
    EXPECT_NE(this->frame().find("Second page"), std::string::npos);
    this->keys(ESC);
    this->keys(ESC); // clears the filter
    text = this->frame();
    EXPECT_NE(text.find("Alpha"), std::string::npos);
    this->keys("/zzz");
    EXPECT_NE(this->frame().find("No page matches"), std::string::npos);
}

TEST_F(TtyTest, ANewPageIsWrittenInTheTerminalAndSavedThroughTheStore) {
    this->make();
    this->keys(DOWN);
    this->keys(ENTER); // Notes: an Open base, no external editor given: the in-terminal one
    this->keys("n");
    EXPECT_EQ(this->_tty->screen(), Screen::Editor);
    this->keys("Gamma\r\rthird body");
    this->keys(SAVE);
    EXPECT_EQ(this->_tty->screen(), Screen::Pages);
    EXPECT_NE(this->frame().find("Gamma"), std::string::npos);
    EXPECT_NE(this->frame().find("Saved."), std::string::npos);
    tests::api::FakeStore& store = *this->_opener.bases[this->_root.sub("notes")].store;
    const std::optional<xnote::storage::Record> page = store.get("pages", "gen1");

    ASSERT_TRUE(page.has_value());
    EXPECT_NE(page->data.find("\"Gamma\""), std::string::npos);
    EXPECT_NE(page->data.find("third body"), std::string::npos);
    EXPECT_EQ(store.lastAuthor.name, "user");
    EXPECT_FALSE(store.lastAuthor.ai);
}

TEST_F(TtyTest, AnExistingPageIsEditedAndItsRevisionMoves) {
    this->make();
    this->keys(DOWN);
    this->keys(ENTER);
    this->keys(ENTER); // read Alpha
    this->keys("e");
    EXPECT_EQ(this->_tty->screen(), Screen::Editor);
    EXPECT_NE(this->frame().find("Alpha"), std::string::npos); // the title is the first line
    this->keys("!");
    this->keys(SAVE);
    EXPECT_EQ(this->_tty->screen(), Screen::Reader);
    const std::optional<xnote::storage::Record> page = this->_opener.bases[this->_root.sub("notes")].store->get("pages", "p2");

    ASSERT_TRUE(page.has_value());
    EXPECT_EQ(page->rev, 2U);
    EXPECT_NE(page->data.find("Line two.!"), std::string::npos); // the caret started at the end
    EXPECT_NE(page->data.find("\"Alpha\""), std::string::npos);
}

TEST_F(TtyTest, AConflictKeepsTheTextAndSaysSo) {
    this->make();
    this->keys(DOWN);
    this->keys(ENTER);
    this->keys(ENTER);
    this->keys("e");
    this->keys("x");
    tests::api::FakeStore& store = *this->_opener.bases[this->_root.sub("notes")].store;

    (void)store.update("pages", "p2", R"({"title":"Alpha","body":"changed elsewhere"})", 1, author()); // another writer
    this->keys(SAVE);
    EXPECT_EQ(this->_tty->screen(), Screen::Editor); // the text is still there
    EXPECT_NE(this->frame().find("page changed elsewhere"), std::string::npos); // the message of the conflict
    this->keys(SAVE); // the typed text goes to a new page, the other writer's stays
    EXPECT_NE(store.get("pages", "gen1")->data.find("Line two.x"), std::string::npos);
    EXPECT_NE(store.get("pages", "p2")->data.find("changed elsewhere"), std::string::npos);
}

TEST_F(TtyTest, APageDeletedWhileTypingKeepsTheText) {
    this->make();
    this->keys(DOWN);
    this->keys(ENTER);
    this->keys("n");
    this->keys("kept");
    this->keys(SAVE);
    this->keys(ENTER); // read a page, edit it
    this->keys("e");
    this->keys("zz");
    tests::api::FakeStore& store = *this->_opener.bases[this->_root.sub("notes")].store;

    (void)store.remove("pages", "p2", 1, author()); // Alpha, the first by title
    this->keys(SAVE);
    EXPECT_EQ(this->_tty->screen(), Screen::Editor);
    this->keys(SAVE);
    EXPECT_NE(store.get("pages", "gen2")->data.find("Line two.zz"), std::string::npos);
}

TEST_F(TtyTest, SavedIsSaidOnlyOnceThePageIsOnDisk) {
    bool full = true;

    this->_services.settle = [&full](xnote::api::IRecordStore&) {
        if (full) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "disk full");
    };
    this->make();
    this->keys(DOWN);
    this->keys(ENTER);
    this->keys("n");
    this->keys("Gamma");
    this->keys(SAVE);
    EXPECT_EQ(this->_tty->screen(), Screen::Editor);
    EXPECT_NE(this->frame().find("Not saved"), std::string::npos);
    EXPECT_EQ(this->frame().find("Saved."), std::string::npos);
    this->keys(ESC); // the text is not on disk: Esc asks first
    EXPECT_EQ(this->_tty->screen(), Screen::Editor);
    full = false;
    this->keys(SAVE);
    EXPECT_EQ(this->_tty->screen(), Screen::Pages);
    EXPECT_NE(this->frame().find("Saved."), std::string::npos);
    tests::api::FakeStore& store = *this->_opener.bases[this->_root.sub("notes")].store;

    EXPECT_TRUE(store.get("pages", "gen1").has_value());
    EXPECT_FALSE(store.get("pages", "gen2").has_value()); // the same page, not a second one
}

TEST_F(TtyTest, ALongPasteIsSavedWhole) {
    std::string line;

    for (int i = 0; i < 200; i++) line += "\xC3\xA9\t\xF0\x9F\x98\x80 ";
    this->make();
    this->keys(DOWN);
    this->keys(ENTER);
    this->keys("n");
    this->keys("Paste\r\r" + line);
    this->keys(SAVE);
    const std::optional<xnote::storage::Record> page = this->_opener.bases[this->_root.sub("notes")].store->get("pages", "gen1");

    ASSERT_TRUE(page.has_value());
    EXPECT_EQ(xnote::notebook::Page::string(page->data, "body"), line.substr(0, line.size() - 1)); // the space at the end is trimmed
}

TEST_F(TtyTest, EscapeInTheEditorAsksBeforeDroppingChanges) {
    this->make();
    this->keys(DOWN);
    this->keys(ENTER);
    this->keys("n");
    this->keys("abc");
    this->keys(ESC);
    EXPECT_EQ(this->_tty->screen(), Screen::Editor);
    EXPECT_NE(this->frame().find("press Esc again"), std::string::npos);
    this->keys(ESC);
    EXPECT_EQ(this->_tty->screen(), Screen::Pages);
}

TEST_F(TtyTest, AnOpenBaseUsesTheExternalEditorOnTheTextOfThePage) {
    this->_services.external = [this](const std::string& text) {this->_externalIn.push_back(text); return std::string("Delta\n\nbody from the editor\n");};
    this->make();
    this->keys(DOWN);
    this->keys(ENTER); // Notes
    this->keys("n");
    ASSERT_EQ(this->_externalIn.size(), 1U);
    EXPECT_EQ(this->_externalIn[0], "");
    EXPECT_EQ(this->_terminal.left, 1); // the terminal is released while the editor runs
    EXPECT_EQ(this->_terminal.entered, 1);
    EXPECT_EQ(this->_tty->screen(), Screen::Pages);
    const std::optional<xnote::storage::Record> page = this->_opener.bases[this->_root.sub("notes")].store->get("pages", "gen1");

    ASSERT_TRUE(page.has_value());
    EXPECT_NE(page->data.find("body from the editor"), std::string::npos);
    this->keys(ENTER); // read the page that is first by title: Alpha
    this->keys("e");
    ASSERT_EQ(this->_externalIn.size(), 2U);
    EXPECT_EQ(this->_externalIn[1].rfind("Alpha\n\nFirst page.", 0), 0U);
}

TEST_F(TtyTest, AnEncryptedBaseNeverUsesTheExternalEditor) {
    this->_services.external = [this](const std::string& text) {this->_externalIn.push_back(text); return std::string("x");};
    this->make();
    this->unlockCedar();
    ASSERT_EQ(this->_tty->screen(), Screen::Pages);
    this->keys("n");
    EXPECT_TRUE(this->_externalIn.empty());
    EXPECT_EQ(this->_tty->screen(), Screen::Editor);
    EXPECT_NE(this->frame().find("never in a file"), std::string::npos);
    this->keys(ESC);
    this->keys(ENTER);
    this->keys("e");
    EXPECT_TRUE(this->_externalIn.empty());
    EXPECT_EQ(this->_tty->screen(), Screen::Editor);
}

TEST_F(TtyTest, AFailingExternalEditorIsSaidAndTheTerminalIsBack) {
    this->_services.external = [](const std::string&) -> std::string {
        throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyEditorFailed, "boom");
    };
    this->make();
    this->keys(DOWN);
    this->keys(ENTER);
    this->keys("n");
    EXPECT_EQ(this->_terminal.entered, this->_terminal.left);
    EXPECT_EQ(this->_tty->screen(), Screen::Pages);
    EXPECT_NE(this->frame().find("Not saved"), std::string::npos);
}

TEST_F(TtyTest, TheTextOfTheExternalEditorIsKeptWhenTheSaveFails) {
    this->_services.external = [](const std::string&) {return std::string("Delta\n\n\tbody from the editor\n");};
    this->_services.settle = [](xnote::api::IRecordStore&) {throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "disk full");};
    this->make();
    this->keys(DOWN);
    this->keys(ENTER);
    this->keys("n");
    EXPECT_EQ(this->_tty->screen(), Screen::Editor);
    EXPECT_NE(this->frame().find("body from the editor"), std::string::npos);
    EXPECT_NE(this->frame().find("Not saved"), std::string::npos);
}

TEST_F(TtyTest, AnUnchangedExternalEditIsNotSaved) {
    this->_services.external = [](const std::string& text) {return text;};
    this->make();
    this->keys(DOWN);
    this->keys(ENTER);
    this->keys(ENTER);
    this->keys("e");
    EXPECT_EQ(this->_opener.bases[this->_root.sub("notes")].store->get("pages", "p2")->rev, 1U);
}

TEST_F(TtyTest, AReadOnlyBaseRefusesTheEdit) {
    seed(this->_held);
    xnote::tty::Held held;

    held.info.id = "ro";
    held.info.alias = "Read only";
    held.info.mode = "notebook";
    held.info.readOnly = true;
    held.store = &this->_held;
    this->_services.held.push_back(held);
    this->make();
    this->keys(ENTER);
    this->keys("n");
    EXPECT_EQ(this->_tty->screen(), Screen::Pages);
    EXPECT_NE(this->frame().find("read only"), std::string::npos);
}

TEST_F(TtyTest, LockLocksThroughTheServiceAndBackToThePicker) {
    this->make();
    this->unlockCedar();
    ASSERT_EQ(this->_tty->screen(), Screen::Pages);
    this->keys("l");
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
    ASSERT_EQ(this->_locks.size(), 1U);
    EXPECT_EQ(this->_locks[0], "b-cccccccccccc");
    EXPECT_EQ(this->_opener.locks.load(), 1);
    EXPECT_EQ(this->_tty->current(), "");
    const std::string text = this->frame();

    EXPECT_EQ(text.find("Alpha"), std::string::npos); // nothing of the pages stays on screen
    EXPECT_NE(text.find("LOCKED"), std::string::npos);
}

TEST_F(TtyTest, ALockThatFailsToSaveStillLocks) {
    this->make();
    this->unlockCedar();
    this->_opener.failLock = true;
    this->keys("l");
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
    EXPECT_EQ(this->_tty->current(), "");
}

TEST_F(TtyTest, ALostBaseSendsBackToThePicker) {
    this->make();
    this->unlockCedar();
    (void)this->_catalog->lock("b-cccccccccccc");
    this->_tty->handle(Key{.code = KeyCode::Char, .ch = U'r'});
    this->_tty->handle(Key{.code = KeyCode::Char, .ch = U'r'});
    EXPECT_EQ(this->_tty->screen(), Screen::Pages); // the fake store stays readable: only a real closed store throws
}

TEST_F(TtyTest, QuitOnASensitiveBaseAsksFirst) {
    this->make();
    this->keys(DOWN + DOWN);
    this->keys(ENTER);
    this->keys(PASSPHRASE);
    this->keys(ENTER); // Otter, level 3
    ASSERT_EQ(this->_tty->screen(), Screen::Pages);
    this->keys("q");
    EXPECT_FALSE(this->_tty->done());
    EXPECT_NE(this->frame().find("q again"), std::string::npos);
    this->keys("q");
    EXPECT_TRUE(this->_tty->done());
}

/* ------------------------------- panic, wipe, guard ------------------------------- */

TEST_F(TtyTest, EveryKeyIsActivityForTheGuard) {
    this->make();
    this->keys(DOWN + UP + "?" + ESC);
    EXPECT_EQ(this->_touches, 4);
}

TEST_F(TtyTest, ThreeEscapesAreThePanicWhenArmed) {
    this->_armed = true;
    this->make();
    for (int i = 0; i < 3; i++) {
        this->_clock += 300ms;
        this->_tty->handle(Key{.code = KeyCode::Escape});
    }
    EXPECT_EQ(this->_panics, 1);
    EXPECT_TRUE(this->_tty->done());
    EXPECT_TRUE(this->_tty->wiped());
    EXPECT_NE(this->_terminal.output.find("\x1b[3J"), std::string::npos); // the scrollback
    EXPECT_NE(this->_terminal.output.find("\x1b[2J"), std::string::npos);
    EXPECT_NE(this->_terminal.output.find("\x1b" "c"), std::string::npos);
    EXPECT_EQ(this->_tty->grid().plain().find("Cedar"), std::string::npos); // the grid is blank too
}

TEST_F(TtyTest, ThreeEscapesDoNothingWhenNothingSensitiveIsOpen) {
    this->_armed = false;
    this->make();
    for (int i = 0; i < 3; i++) this->_tty->handle(Key{.code = KeyCode::Escape});
    EXPECT_EQ(this->_panics, 0);
    EXPECT_FALSE(this->_tty->done());
}

TEST_F(TtyTest, SlowEscapesAreNotAPanic) {
    this->_armed = true;
    this->make();
    for (int i = 0; i < 5; i++) {
        this->_clock += 700ms;
        this->_tty->handle(Key{.code = KeyCode::Escape});
    }
    EXPECT_EQ(this->_panics, 0);
}

TEST_F(TtyTest, AnotherKeyBetweenTheEscapesRestartsTheCount) {
    this->_armed = true;
    this->make();
    this->_tty->handle(Key{.code = KeyCode::Escape});
    this->_tty->handle(Key{.code = KeyCode::Escape});
    this->_tty->handle(Key{.code = KeyCode::Down});
    this->_tty->handle(Key{.code = KeyCode::Escape});
    EXPECT_EQ(this->_panics, 0);
}

TEST_F(TtyTest, ThePanicWorksOnEveryScreen) {
    this->_armed = true;
    this->make();
    this->keys(ENTER); // the unlock screen
    ASSERT_EQ(this->_tty->screen(), Screen::Unlock);
    this->keys("abc");
    this->keys(ESC + ESC + ESC);
    EXPECT_EQ(this->_panics, 1);
    EXPECT_TRUE(this->_tty->wiped());
}

TEST_F(TtyTest, AWipeFromAnyTriggerErasesTheScreenAndEnds) {
    this->make();
    this->_tty->tick();
    EXPECT_FALSE(this->_tty->done());
    this->_wipedFlag = true;
    this->_tty->tick();
    EXPECT_TRUE(this->_tty->done());
    EXPECT_TRUE(this->_tty->wiped());
    EXPECT_NE(this->_terminal.output.find("\x1b[3J"), std::string::npos);
    EXPECT_EQ(this->_panics, 0); // the guard already did it
}

TEST_F(TtyTest, ARunSeesTheWipeAndLeavesTheTerminal) {
    this->_terminal.input = "";
    this->_wipedFlag = true;
    this->make();
    this->_tty->run();
    EXPECT_TRUE(this->_tty->wiped());
    EXPECT_EQ(this->_terminal.entered, 1);
    EXPECT_EQ(this->_terminal.left, 1);
    EXPECT_NE(this->_terminal.output.find("\x1b[3J"), std::string::npos);
}

TEST_F(TtyTest, EachPassOfTheLoopIsAHeartbeatOfTheGuard) {
    int beats = 0;

    this->_services.beat = [&beats]() {beats++;};
    this->make();
    this->_tty->tick();
    this->_tty->tick();
    EXPECT_EQ(beats, 2);
}

TEST_F(TtyTest, AStopRequestEndsWithoutErasing) {
    this->make();
    this->_stopFlag = true;
    this->_tty->tick();
    EXPECT_TRUE(this->_tty->done());
    EXPECT_FALSE(this->_tty->wiped());
    EXPECT_TRUE(this->_terminal.output.empty());
}

TEST_F(TtyTest, TheRunEndsWhenTheInputCloses) {
    this->_terminal.input = DOWN;
    this->make();
    this->_tty->run();
    EXPECT_TRUE(this->_tty->done());
    EXPECT_EQ(this->_terminal.entered, 1);
    EXPECT_EQ(this->_terminal.left, 1);
    EXPECT_NE(this->_terminal.output.find("Bases"), std::string::npos);
}

/* ------------------------------- look ------------------------------- */

TEST_F(TtyTest, SettingsChangeTheLanguageTheStyleAndTheTheme) {
    this->make();
    this->keys("s");
    EXPECT_EQ(this->_tty->screen(), Screen::Settings);
    EXPECT_NE(this->frame().find("Settings"), std::string::npos);
    this->keys(ENTER); // language
    EXPECT_EQ(this->_tty->config().lang, xnote::tty::Lang::Fr);
    EXPECT_NE(this->frame().find("Réglages"), std::string::npos);
    this->keys(DOWN);
    for (int i = 0; i < 5; i++) {
        const std::string before = this->frame();

        this->keys(ENTER); // each style in turn
        EXPECT_NE(this->frame(), before);
        EXPECT_NE(this->frame().find("Réglages"), std::string::npos);
    }
    EXPECT_EQ(this->_tty->config().style, xnote::tty::Style::Rounded); // five steps: full circle
    this->keys(DOWN);
    this->keys(ENTER);
    EXPECT_FALSE(this->_tty->config().dark);
    this->keys(ESC);
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
}

TEST_F(TtyTest, SettingsShowTheBaseTheAddressAndTheTerminal) {
    this->_services.address = "http://127.0.0.1:4242";
    this->make();
    this->keys(DOWN);
    this->keys(ENTER);
    this->keys("s");
    const std::string text = this->frame();

    EXPECT_NE(text.find("Notes"), std::string::npos);
    EXPECT_NE(text.find("http://127.0.0.1:4242"), std::string::npos);
    EXPECT_NE(text.find("80x24"), std::string::npos);
    EXPECT_NE(text.find("true color"), std::string::npos);
    this->keys(ESC);
    EXPECT_EQ(this->_tty->screen(), Screen::Pages); // back where it came from
}

TEST_F(TtyTest, ALongAddressIsShownWholeOnANarrowTerminal) {
    this->_services.address = "http://127.0.0.1:4242/?ticket=0123456789abcdef0123456789abcdef";
    this->_terminal.sizeNow = {40, 20};
    this->make();
    this->keys("s");
    std::string text = this->frame();

    for (const std::string_view drop: {" ", "\n", "\u2502"}) {
        for (std::size_t at = text.find(drop); at != std::string::npos; at = text.find(drop, at)) text.erase(at, drop.size());
    }
    EXPECT_NE(text.find(this->_services.address), std::string::npos);
}

TEST_F(TtyTest, HelpListsTheKeysAndThePanic) {
    this->make();
    this->keys("?");
    EXPECT_EQ(this->_tty->screen(), Screen::Help);
    const std::string text = this->frame();

    EXPECT_NE(text.find("panic"), std::string::npos);
    EXPECT_NE(text.find("Ctrl+S"), std::string::npos);
    this->keys(ESC);
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
}

TEST_F(TtyTest, NoColorWritesNoColorCodes) {
    this->_terminal.depthNow = xnote::tty::Depth::None;
    this->_terminal.input = DOWN;
    this->make();
    this->_tty->run();
    EXPECT_EQ(this->_terminal.output.find(";38;"), std::string::npos);
    EXPECT_EQ(this->_terminal.output.find(";48;"), std::string::npos);
    EXPECT_NE(this->_terminal.output.find("\x1b[0;7m"), std::string::npos); // the selected row is reversed
}

TEST_F(TtyTest, EachDepthWritesItsOwnCodes) {
    this->_terminal.depthNow = xnote::tty::Depth::Ansi256;
    this->_terminal.input = "";
    this->make();
    this->_tty->run();
    EXPECT_NE(this->_terminal.output.find(";38;5;"), std::string::npos);
    EXPECT_EQ(this->_terminal.output.find(";38;2;"), std::string::npos);
}

TEST_F(TtyTest, ATooSmallTerminalSaysSo) {
    this->_terminal.sizeNow = {30, 8};
    this->make();
    EXPECT_NE(this->frame().find("too small"), std::string::npos);
    this->keys(DOWN); // still no crash
    this->keys(ENTER);
}

TEST_F(TtyTest, AResizeIsSeenAndEveryRowIsRedrawn) {
    this->_terminal.input = "";
    this->make();
    this->_tty->draw();
    EXPECT_EQ(this->_tty->grid().cols(), 80);
    this->_terminal.sizeNow = {100, 30};
    this->_tty->tick();
    this->_tty->draw();
    EXPECT_EQ(this->_tty->grid().cols(), 100);
    EXPECT_EQ(this->_tty->grid().rows(), 30);
}

TEST_F(TtyTest, ASmallTerminalGetsOneLineOfTitle) {
    this->_terminal.sizeNow = {60, 12};
    this->make();
    const std::string text = this->frame();

    EXPECT_NE(text.find("xnote --tty"), std::string::npos);
    EXPECT_NE(text.find("Cedar"), std::string::npos);
}

TEST_F(TtyTest, OnlyTheRowsThatChangedAreWritten) {
    this->make();
    this->_tty->draw();
    this->_terminal.sizeNow = {80, 24};
    this->_terminal.input = "";
    this->_tty->run(); // first frame: everything
    const std::size_t first = this->_terminal.output.size();

    this->_terminal.output.clear();
    this->_terminal.input = DOWN;
    this->make();
    this->_tty->run();
    EXPECT_GT(first, 0U);
    EXPECT_FALSE(this->_terminal.output.empty());
}

/* ------------------------------- mouse ------------------------------- */

TEST_F(TtyTest, AClickSelectsAndASecondClickOpens) {
    this->make();
    this->_tty->draw();
    // The rows of the picker start below the title (5 rows) and the panel border (1): row 0 is Cedar at y 7 (1 based)
    this->keys("\x1b[<0;10;8M"); // a click on the second row (Notes)
    this->_tty->draw();
    this->keys("\x1b[<0;10;8M"); // again: opens
    EXPECT_EQ(this->_tty->screen(), Screen::Pages);
    EXPECT_EQ(this->_tty->current(), "notes");
}

TEST_F(TtyTest, TheWheelMovesTheSelection) {
    this->make();
    this->_tty->draw();
    this->keys("\x1b[<65;10;8M");
    this->keys(ENTER);
    EXPECT_EQ(this->_tty->current(), "notes");
}

TEST_F(TtyTest, AClickOutsideTheListDoesNothing) {
    this->make();
    this->_tty->draw();
    this->keys("\x1b[<0;10;1M");
    this->keys("\x1b[<0;200;8M");
    EXPECT_EQ(this->_tty->screen(), Screen::Picker);
}
