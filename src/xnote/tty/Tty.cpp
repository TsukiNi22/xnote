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
##  The terminal UI: services, keys and screens of the picker, the unlock, the pages, the reader, the editor and the settings
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/notebook/content/Check.hpp"
#include "xnote/notebook/content/Page.hpp"
#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/api/IWorkerAccess.hpp"
#include "xnote/install/Levels.hpp"
#include "xnote/api/wire/Json.hpp"
#include "xnote/tty/term/Text.hpp"
#include "xnote/tty/Strings.hpp"
#include "xnote/tty/Tty.hpp"
#include <algorithm>
#include <future>
#include <cctype>
#include <chrono>
#include <array>
#include <span>

using xnote::tty::Key;
using xnote::tty::KeyCode;
using xnote::tty::Screen;
using xnote::tty::Tone;

static constexpr std::size_t PASSPHRASE_MAX = 1024; // bytes
static constexpr int READ_SLICE_MS = 100; // the loop wakes at this rhythm to look at a wipe, a stop or a resize
static constexpr int ESCAPE_WAIT_MS = 30; // a lone ESC is a key when nothing follows within this
static constexpr std::chrono::seconds SAVE_WAIT{10}; // under the heartbeat limit of the guard
static constexpr std::chrono::milliseconds SAVE_SLICE{100};

static bool is_code(const utils::exception::IException& e, const utils::exception::ExternalCode code)
{
    return e.getCode() == static_cast<utils::exception::InternalCode>(code);
}

xnote::tty::Tty::Tty(xnote::tty::ITerminal& terminal, xnote::tty::Services services, const xnote::tty::Config& config):
    _terminal(terminal), _services(std::move(services)), _config(config)
{
    this->_pass.reserve(PASSPHRASE_MAX);
    this->_size = terminal.size();
    this->_depth = terminal.depth();
    this->refresh_();
    for (const xnote::tty::Held& held: this->_services.held) {
        xnote::tty::Tty::Session session;

        session.info = held.info;
        session.store = held.store;
        this->_sessions[held.info.id] = session;
    }
    if (!this->_services.launchBase.empty()) this->startUnlock_(this->_services.launchBase);
    else if (this->_services.mainRole && this->_services.wizard != nullptr && this->_rows.empty()) this->startWizard_(); // nothing to open: the wizard
}

xnote::tty::Tty::~Tty()
{
    this->_editor.wipe();
    this->_pass2.clear();
    this->_body.assign(this->_body.size(), '\0');
}

/* ---------- tools ---------- */

void xnote::tty::Tty::say_(const std::string& text, const xnote::tty::Tone tone)
{
    this->_message = xnote::tty::Tty::Message{text, tone};
}

void xnote::tty::Tty::go_(const xnote::tty::Screen screen)
{
    if ((screen == Screen::Settings || screen == Screen::Help) && this->_screen != Screen::Settings && this->_screen != Screen::Help) this->_before = this->_screen;
    this->_screen = screen;
    this->_message.reset();
}

xnote::tty::Tty::Session* xnote::tty::Tty::session_(void)
{
    const auto it = this->_sessions.find(this->_current);

    return it == this->_sessions.end() ? nullptr : &it->second;
}

void xnote::tty::Tty::lost_(const std::string& why)
{
    this->say_(this->tr_("pages.lost", {{"why", why}}), Tone::Danger);
    this->_sessions.erase(this->_current);
    this->_current.clear();
    this->_pages.clear();
    this->refresh_();
    this->go_(Screen::Picker);
    this->_message = xnote::tty::Tty::Message{this->tr_("pages.lost", {{"why", why}}), Tone::Danger};
}

/* ---------- picker ---------- */

void xnote::tty::Tty::refresh_(void)
{
    this->_rows.clear();
    for (const xnote::tty::Held& held: this->_services.held) {
        xnote::tty::Tty::Row row;

        row.id = held.info.id;
        row.name = !held.info.displayName.empty() ? held.info.displayName : (!held.info.alias.empty() ? held.info.alias : held.info.id);
        row.mode = held.info.mode;
        row.level = held.info.level;
        row.held = true;
        this->_rows.push_back(row);
    }
    if (this->_services.catalog != nullptr) {
        std::vector<xnote::install::BaseEntry> entries;

        try {
            entries = this->_services.catalog->list();
        } catch (const utils::exception::IException& e) {
            this->say_(e.what(), Tone::Danger);
        }
        for (const xnote::install::BaseEntry& entry: entries) {
            if (std::any_of(this->_rows.begin(), this->_rows.end(), [&entry](const xnote::tty::Tty::Row& row) {return row.id == entry.id;})) continue;
            xnote::tty::Tty::Row row;

            row.id = entry.id;
            row.name = !entry.displayName.empty() ? entry.displayName : (!entry.alias.empty() ? entry.alias : entry.id);
            row.mode = entry.mode;
            row.level = entry.level;
            row.state = entry.refused ? 3 : (entry.locked ? 1 : (this->_services.catalog->isUnlocked(entry.id) ? 2 : 0));
            this->_rows.push_back(row);
        }
    }
    this->_pick = std::min(this->_pick, this->_rows.empty() ? std::size_t(0) : this->_rows.size() - 1);
}

void xnote::tty::Tty::adopt_(const xnote::install::OpenedBase& opened, const bool catalog)
{
    xnote::tty::Tty::Session session;

    session.info.id = opened.entry.id;
    session.info.alias = opened.entry.alias;
    session.info.displayName = opened.entry.displayName;
    session.info.mode = opened.entry.mode;
    session.info.kind = opened.entry.kind;
    session.info.level = opened.entry.level;
    session.info.name = opened.entry.name;
    session.info.owner = opened.entry.owner;
    session.info.created = opened.entry.created;
    session.info.readOnly = opened.entry.readOnly;
    session.store = opened.store;
    session.catalog = catalog;
    this->_sessions[session.info.id] = session;
    if (this->_services.opened) this->_services.opened(opened);
}

void xnote::tty::Tty::openSession_(const std::string& id)
{
    this->_current = id;
    this->_filter.clear();
    this->_filtering = false;
    this->_pick = 0;
    this->reload_();
    if (this->_screen != Screen::Picker || !this->_current.empty()) this->go_(Screen::Pages);
}

void xnote::tty::Tty::enter_(const xnote::tty::Tty::Row& row)
{
    if (row.state == 3) {this->say_(this->tr_("picker.refused"), Tone::Warn); return;}
    if (this->_sessions.count(row.id) > 0) {
        this->_pick = 0;
        this->openSession_(row.id);
        return;
    }
    if (row.state == 1) {this->startUnlock_(row.id); return;}
    if (row.state == 2) { // unlocked by the web UI: the API registry holds it, join it
        this->joinShared_(row.id);
        return;
    }
    try { // an Open base from the catalog
        const xnote::install::OpenedBase opened = this->_services.catalog->open(row.id, false);

        this->adopt_(opened, true);
        this->openSession_(row.id);
    } catch (const utils::exception::IException& e) {
        if (is_code(e, utils::exception::ExternalCode::InstallAlreadyUnlocked)) this->joinShared_(row.id);
        else this->say_(e.what(), Tone::Danger);
    }
}

void xnote::tty::Tty::startUnlock_(const std::string& id)
{
    this->_target = id;
    this->_pass.clear();
    this->_pass.reserve(PASSPHRASE_MAX);
    this->_passChars = 0;
    this->go_(Screen::Unlock);
}

void xnote::tty::Tty::submitUnlock_(void)
{
    if (this->_services.catalog == nullptr || this->_pass.empty()) return;
    // The slow Argon2id runs on this thread: the screen says so first
    this->_unlocking = true;
    this->draw();
    this->present_(false);
    xnote::install::UnlockOutcome outcome;
    bool failed = false;

    try {
        outcome = this->_services.catalog->unlock(this->_target, this->_pass, false);
    } catch (const utils::exception::IException& e) {
        failed = true;
        if (is_code(e, utils::exception::ExternalCode::InstallUnlockBusy)) this->say_(this->tr_("unlock.running"), Tone::Warn);
        else if (is_code(e, utils::exception::ExternalCode::InstallAlreadyUnlocked)) this->joinShared_(this->_target);
        else this->say_(this->tr_("unlock.failed", {{"why", e.what()}}), Tone::Danger);
    }
    this->_unlocking = false;
    this->_pass.clear(); // wiped and freed whatever the answer
    this->_pass.reserve(PASSPHRASE_MAX);
    this->_passChars = 0;
    if (failed) return;
    switch (outcome.status) {
        case xnote::install::UnlockStatus::Opened:
            this->adopt_(outcome.opened, true);
            this->openSession_(outcome.opened.entry.id);
            break;
        case xnote::install::UnlockStatus::WrongPassphrase:
            if (outcome.remaining.has_value()) this->say_(this->tr_("unlock.remaining", {{"n", std::to_string(*outcome.remaining)}}), Tone::Danger);
            else this->say_(this->tr_("unlock.wrong"), Tone::Danger);
            break;
        case xnote::install::UnlockStatus::Destroyed:
            this->refresh_();
            this->go_(Screen::Picker);
            this->say_(this->tr_("picker.destroyed"), Tone::Danger);
            break;
    }
}

/* ---------- pages ---------- */

void xnote::tty::Tty::reload_(void)
{
    xnote::tty::Tty::Session* session = this->session_();

    this->_pages.clear();
    if (session == nullptr) return;
    try {
        xnote::storage::Query query;

        query.kind = "pages";
        for (;;) {
            const xnote::storage::Page page = session->store->list(query);

            for (const xnote::storage::Record& record: page.records) {
                if (record.deleted) continue;
                xnote::tty::Tty::PageRow row;

                row.id = record.id;
                row.title = xnote::notebook::Page::text(record.data, xnote::tty::Strings::code(this->_config.lang), true);
                if (row.title.empty()) row.title = this->tr_("reader.untitled");
                row.folder = xnote::notebook::Page::string(record.data, "folder");
                this->_pages.push_back(row);
            }
            if (page.next.empty() || this->_pages.size() > 100000) break;
            query.cursor = page.next;
        }
    } catch (const utils::exception::IException& e) {
        this->lost_(e.what());
        return;
    }
    std::stable_sort(this->_pages.begin(), this->_pages.end(), [](const xnote::tty::Tty::PageRow& a, const xnote::tty::Tty::PageRow& b) {
        const std::function<std::string(std::string)> fold = [](std::string text) {for (char& c: text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return text;};

        return fold(a.title) < fold(b.title);
    });
    this->_pick = std::min(this->_pick, this->_pages.empty() ? std::size_t(0) : this->_pages.size() - 1);
}

std::vector<std::size_t> xnote::tty::Tty::visible_(void) const
{
    std::vector<std::size_t> out;
    std::string needle = this->_filter;

    for (char& c: needle) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (std::size_t i = 0; i < this->_pages.size(); i++) {
        std::string title = this->_pages[i].title;

        for (char& c: title) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (needle.empty() || title.find(needle) != std::string::npos) out.push_back(i);
    }
    return out;
}

void xnote::tty::Tty::read_(const std::string& id)
{
    xnote::tty::Tty::Session* session = this->session_();

    if (session == nullptr) return;
    try {
        const std::optional<xnote::storage::Record> record = session->store->get("pages", id);

        if (!record.has_value() || record->deleted) {this->reload_(); return;}
        this->_pageId = id;
        this->_editRev = record->rev;
        this->_body = xnote::notebook::Page::text(record->data, xnote::tty::Strings::code(this->_config.lang), false);
        this->_wrapped.clear();
        this->_wrappedWidth = 0;
        this->_scroll = 0;
        this->go_(Screen::Reader);
    } catch (const utils::exception::IException& e) {
        this->lost_(e.what());
    }
}

void xnote::tty::Tty::beginEdit_(const bool fresh)
{
    xnote::tty::Tty::Session* session = this->session_();

    if (session == nullptr) return;
    if (session->info.readOnly) {this->say_(this->tr_("pages.readonly"), Tone::Warn); return;}
    std::string text;

    this->_editId.clear();
    this->_editRev = 0;
    this->_editReturn = !fresh;
    if (!fresh) {
        try {
            const std::optional<xnote::storage::Record> record = session->store->get("pages", this->_pageId);

            if (!record.has_value() || record->deleted) {this->reload_(); return;}
            this->_editId = this->_pageId;
            this->_editRev = record->rev;
            text = xnote::notebook::Page::string(record->data, "title") + "\n\n" + xnote::notebook::Page::string(record->data, "body");
        } catch (const utils::exception::IException& e) {
            this->lost_(e.what());
            return;
        }
    }
    const bool encrypted = xnote::install::Levels::encrypted(session->info.level);

    if (!encrypted && this->_services.external) { // an Open base: the editor of the user on a private temporary file
        std::string edited;

        this->_terminal.leave();
        try {
            edited = this->_services.external(text);
        } catch (const utils::exception::IException& e) {
            this->_terminal.enter();
            this->_shown.clear();
            this->say_(this->tr_("edit.failed", {{"why", e.what()}}), Tone::Danger);
            return;
        }
        this->_terminal.enter();
        this->_shown.clear(); // the terminal was repainted by the editor
        if (edited == text) {this->say_(this->tr_("edit.unchanged"), Tone::Info); return;}
        this->finishEdit_(edited);
        return;
    }
    this->_editor.set(text);
    this->go_(Screen::Editor);
}

void xnote::tty::Tty::finishEdit_(const std::string& text)
{
    xnote::tty::Tty::Session* session = this->session_();

    if (session == nullptr) return;
    // First line: the title. A blank line, then the body
    const std::size_t eol = text.find('\n');
    std::string title = text.substr(0, eol);
    std::string body = eol == std::string::npos ? "" : text.substr(eol + 1);

    while (!title.empty() && (title.back() == '\r' || title.back() == ' ')) title.pop_back();
    if (!body.empty() && body.front() == '\n') body.erase(0, 1);
    while (!body.empty() && (body.back() == '\n' || body.back() == ' ' || body.back() == '\r')) body.pop_back();
    const std::string patch = "{\"title\":" + xnote::api::Json::escape(title) + ",\"body\":" + xnote::api::Json::escape(body) + "}";
    const xnote::storage::Author author = xnote::notebook::Check::author("user", false);
    bool gone = false; // the page under the editor was changed or deleted by someone else

    try {
        if (this->_editId.empty()) {
            const std::string data = xnote::notebook::Check::normalize("pages", patch, author);
            const xnote::storage::Record created = session->store->create("pages", "", data, author);

            this->_pageId = created.id;
            this->_editId = created.id; // a save tried again writes the same page
            this->_editRev = created.rev;
        } else {
            const std::optional<xnote::storage::Record> record = session->store->get("pages", this->_editId);

            if (!record.has_value() || record->deleted) gone = true;
            else {
                const std::string merged = xnote::api::Json::mergePatch(record->data, patch);
                const std::string data = xnote::notebook::Check::normalize("pages", merged, author);

                this->_editRev = session->store->update("pages", this->_editId, data, this->_editRev, author).rev;
            }
        }
        if (!gone) this->settle_(*session->store);
    } catch (const utils::exception::IException& e) {
        if (is_code(e, utils::exception::ExternalCode::StorageConflict)) gone = true;
        else {
            this->keep_(text);
            this->say_(this->tr_("edit.failed", {{"why", e.what()}}), Tone::Danger);
            return;
        }
    }
    if (gone) { // the next Ctrl+S writes the text as a new page, the other writer's stays
        this->_editId.clear();
        this->keep_(text);
        this->say_(this->tr_("edit.conflict"), Tone::Danger);
        return;
    }
    this->_editor.wipe();
    this->reload_();
    if (this->_editReturn) this->read_(this->_pageId);
    else this->go_(Screen::Pages);
    this->say_(this->tr_("edit.saved"), Tone::Ok);
}

// Returns once the written page is on disk (a sealed base is saved a moment after the change), throws when it is not
void xnote::tty::Tty::settle_(xnote::api::IRecordStore& store) const
{
    if (this->_services.settle) {this->_services.settle(store); return;}
    const xnote::api::IWorkerAccess* access = dynamic_cast<const xnote::api::IWorkerAccess*>(&store);

    if (access == nullptr) return;
    std::future<void> saved = access->getWorker().flush();
    const std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::now() + SAVE_WAIT;

    while (saved.wait_for(SAVE_SLICE) != std::future_status::ready) {
        if (this->_services.beat) this->_services.beat(); // a slow disk is not a dead interface
        if (std::chrono::steady_clock::now() > deadline) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "the base is not written to disk yet");
    }
    saved.get();
}

// A text that could not be saved stays in the in-terminal editor, whichever editor it was typed in
void xnote::tty::Tty::keep_(const std::string& text)
{
    if (this->_screen != Screen::Editor) {
        this->_editor.set(text);
        this->go_(Screen::Editor);
    }
    this->_editor.unsaved();
}

void xnote::tty::Tty::lock_(void)
{
    xnote::tty::Tty::Session* session = this->session_();

    if (session == nullptr) return;
    const bool catalog = session->catalog;
    const std::string id = this->_current;

    this->_body.assign(this->_body.size(), '\0');
    this->_body.clear();
    this->_wrapped.clear();
    this->_pages.clear();
    this->_editor.wipe();
    if (catalog) {
        std::string why;

        try {
            if (this->_services.lock) this->_services.lock(id);
            else if (this->_services.catalog != nullptr) (void)this->_services.catalog->lock(id);
        } catch (const utils::exception::IException& e) { // the base is locked anyway
            why = e.what();
        }
        this->_sessions.erase(id);
        this->_current.clear();
        this->refresh_();
        this->go_(Screen::Picker);
        if (!why.empty()) this->say_(why, Tone::Warn);
        return;
    }
    this->_current.clear(); // a held base stays open: back to the picker
    this->refresh_();
    this->go_(Screen::Picker);
}

/* ---------- keys ---------- */

void xnote::tty::Tty::wipeScreen_(void)
{
    this->_wiped = true;
    this->_quit = true;
    this->_body.assign(this->_body.size(), '\0');
    this->_body.clear();
    this->_pages.clear();
    this->_wrapped.clear();
    this->_editor.wipe();
    this->_pass.clear();
    this->_grid.clear();
    this->_terminal.write(xnote::tty::panic_sequence());
    this->_shown.clear();
}

void xnote::tty::Tty::move_(const int delta, const std::size_t count, std::size_t& pick)
{
    if (count == 0) {pick = 0; return;}
    const long next = static_cast<long>(pick) + delta;

    pick = static_cast<std::size_t>(std::clamp<long>(next, 0, static_cast<long>(count) - 1));
}

void xnote::tty::Tty::handle(const xnote::tty::Key& key)
{
    if (this->_services.touch) this->_services.touch();
    if (key.code == KeyCode::Escape) {
        // The panic key: the same rule as the web page, armed while a sealed or sensitive base is unlocked
        if (this->_services.armed && this->_services.armed() && this->_panic.press(this->now_())) {
            if (this->_services.panic) this->_services.panic();
            this->wipeScreen_();
            return;
        }
    } else this->_panic.reset();
    if (key.code == KeyCode::Resize) return;
    if (key.code == KeyCode::Interrupt) {this->_quit = true; return;} // raw mode: Ctrl+C is a key; the bases are closed with the app
    if (key.code != KeyCode::Char || key.ch != U'q') this->_quitAsked = false;
    this->key_(key);
}

void xnote::tty::Tty::key_(const xnote::tty::Key& key)
{
    if (key.code == KeyCode::Mouse) {this->mouse_(key); return;}
    if (this->_message.has_value() && key.code != KeyCode::None && this->_screen != Screen::Unlock && this->_screen != Screen::Wizard) this->_message.reset();
    switch (this->_screen) {
        case Screen::Picker:   this->picker_(key); break;
        case Screen::Unlock:   this->unlock_(key); break;
        case Screen::Pages:    this->pages_(key); break;
        case Screen::Reader:   this->reader_(key); break;
        case Screen::Editor:   this->editor_(key); break;
        case Screen::Settings: this->settings_(key); break;
        case Screen::Wizard:   this->wizardKey_(key); break;
        case Screen::Prompt:   this->promptKey_(key); break;
        case Screen::Help:
            if (key.code == KeyCode::Escape || key.code == KeyCode::Enter || key.code == KeyCode::Help || (key.code == KeyCode::Char && (key.ch == U'q' || key.ch == U'?')))
                this->_screen = this->_before;
            break;
    }
}

// q on a list screen: a first press asks, the second quits; Esc and q on the picker leave
void xnote::tty::Tty::picker_(const xnote::tty::Key& key)
{
    switch (key.code) {
        case KeyCode::Up:       this->move_(-1, this->_rows.size(), this->_pick); break;
        case KeyCode::Down:     this->move_(1, this->_rows.size(), this->_pick); break;
        case KeyCode::PageUp:   this->move_(-10, this->_rows.size(), this->_pick); break;
        case KeyCode::PageDown: this->move_(10, this->_rows.size(), this->_pick); break;
        case KeyCode::Home:     this->_pick = 0; break;
        case KeyCode::End:      this->_pick = this->_rows.empty() ? 0 : this->_rows.size() - 1; break;
        case KeyCode::Enter:
            if (this->_pick < this->_rows.size()) this->enter_(this->_rows[this->_pick]);
            break;
        case KeyCode::Help:     this->go_(Screen::Help); break;
        case KeyCode::Escape:   if (!this->_current.empty()) this->go_(Screen::Pages); break;
        case KeyCode::Char:
            if (key.ctrl || key.alt) break;
            if (key.ch == U'q') this->_quit = true;
            else if (key.ch == U'?') this->go_(Screen::Help);
            else if (key.ch == U's') this->go_(Screen::Settings);
            else if (key.ch == U'r') this->refresh_();
            else if (key.ch == U'w' && this->_services.wizard != nullptr && this->_services.mainRole) this->startWizard_();
            else if (key.ch == U'd' && this->_services.catalog != nullptr) this->startPrompt_(xnote::tty::PromptKind::Scan, "");
            else if (key.ch == U'j') this->move_(1, this->_rows.size(), this->_pick);
            else if (key.ch == U'k') this->move_(-1, this->_rows.size(), this->_pick);
            else if (key.ch >= U'1' && key.ch <= U'9' && static_cast<std::size_t>(key.ch - U'1') < this->_rows.size()) this->_pick = static_cast<std::size_t>(key.ch - U'1');
            break;
        default: break;
    }
}

void xnote::tty::Tty::unlock_(const xnote::tty::Key& key)
{
    if (this->_unlocking) return;
    switch (key.code) {
        case KeyCode::Escape:
            this->_pass.clear();
            this->_pass.reserve(PASSPHRASE_MAX);
            this->_passChars = 0;
            this->refresh_();
            this->go_(Screen::Picker);
            break;
        case KeyCode::Enter:
            this->_message.reset();
            this->submitUnlock_();
            break;
        case KeyCode::Backspace:
        case KeyCode::Char:
            this->typeSecret_(key, this->_pass, this->_passChars);
            break;
        default: break;
    }
}

void xnote::tty::Tty::pages_(const xnote::tty::Key& key)
{
    const std::vector<std::size_t> shown = this->visible_();

    if (this->_filtering) {
        switch (key.code) {
            case KeyCode::Escape: this->_filter.clear(); this->_filtering = false; this->_pick = 0; break;
            case KeyCode::Enter:  this->_filtering = false; break;
            case KeyCode::Backspace:
                while (!this->_filter.empty() && (static_cast<unsigned char>(this->_filter.back()) & 0xC0U) == 0x80U) this->_filter.pop_back();
                if (!this->_filter.empty()) this->_filter.pop_back();
                this->_pick = 0;
                break;
            case KeyCode::Up:   this->move_(-1, shown.size(), this->_pick); break;
            case KeyCode::Down: this->move_(1, shown.size(), this->_pick); break;
            case KeyCode::Char:
                if (!key.ctrl && !key.alt && this->_filter.size() < 200) {xnote::tty::text::encode(key.ch, this->_filter); this->_pick = 0;}
                break;
            default: break;
        }
        return;
    }
    switch (key.code) {
        case KeyCode::Up:       this->move_(-1, shown.size(), this->_pick); break;
        case KeyCode::Down:     this->move_(1, shown.size(), this->_pick); break;
        case KeyCode::PageUp:   this->move_(-10, shown.size(), this->_pick); break;
        case KeyCode::PageDown: this->move_(10, shown.size(), this->_pick); break;
        case KeyCode::Home:     this->_pick = 0; break;
        case KeyCode::End:      this->_pick = shown.empty() ? 0 : shown.size() - 1; break;
        case KeyCode::Enter:
            if (this->_pick < shown.size()) this->read_(this->_pages[shown[this->_pick]].id);
            break;
        case KeyCode::Help:     this->go_(Screen::Help); break;
        case KeyCode::Escape:
            if (!this->_filter.empty()) {this->_filter.clear(); this->_pick = 0;}
            else {this->refresh_(); this->go_(Screen::Picker);}
            break;
        case KeyCode::Char:
            if (key.ctrl || key.alt) break;
            if (key.ch == U'q') {
                const xnote::tty::Tty::Session* session = this->session_();

                if (session != nullptr && xnote::install::Levels::sensitive(session->info.level) && !this->_quitAsked) {this->_quitAsked = true; this->say_(this->tr_("quit.sure"), Tone::Warn);}
                else this->_quit = true;
            } else if (key.ch == U'?') this->go_(Screen::Help);
            else if (key.ch == U'/') {this->_filtering = true;}
            else if (key.ch == U'n') this->beginEdit_(true);
            else if (key.ch == U'l') this->lock_();
            else if (key.ch == U'b') {this->refresh_(); this->go_(Screen::Picker);}
            else if (key.ch == U's') this->go_(Screen::Settings);
            else if (key.ch == U'r') this->reload_();
            else if (key.ch == U'j') this->move_(1, shown.size(), this->_pick);
            else if (key.ch == U'k') this->move_(-1, shown.size(), this->_pick);
            break;
        default: break;
    }
}

void xnote::tty::Tty::reader_(const xnote::tty::Key& key)
{
    const std::size_t page = static_cast<std::size_t>(std::max(this->_size.rows - 10, 3));
    const std::size_t last = this->_wrapped.empty() ? 0 : this->_wrapped.size() - 1;

    switch (key.code) {
        case KeyCode::Up:       this->_scroll = this->_scroll > 0 ? this->_scroll - 1 : 0; break;
        case KeyCode::Down:     this->_scroll = std::min(this->_scroll + 1, last); break;
        case KeyCode::PageUp:   this->_scroll = this->_scroll > page ? this->_scroll - page : 0; break;
        case KeyCode::PageDown: this->_scroll = std::min(this->_scroll + page, last); break;
        case KeyCode::Home:     this->_scroll = 0; break;
        case KeyCode::End:      this->_scroll = last; break;
        case KeyCode::Help:     this->go_(Screen::Help); break;
        case KeyCode::Escape:
        case KeyCode::Backspace:
            this->_body.assign(this->_body.size(), '\0');
            this->_body.clear();
            this->_wrapped.clear();
            this->go_(Screen::Pages);
            break;
        case KeyCode::Char:
            if (key.ctrl || key.alt) break;
            if (key.ch == U'q') this->_quit = true;
            else if (key.ch == U'?') this->go_(Screen::Help);
            else if (key.ch == U'e') this->beginEdit_(false);
            else if (key.ch == U'j') this->_scroll = std::min(this->_scroll + 1, last);
            else if (key.ch == U'k') this->_scroll = this->_scroll > 0 ? this->_scroll - 1 : 0;
            else if (key.ch == U' ') this->_scroll = std::min(this->_scroll + page, last);
            else if (key.ch == U's') this->go_(Screen::Settings);
            break;
        default: break;
    }
}

void xnote::tty::Tty::editor_(const xnote::tty::Key& key)
{
    switch (this->_editor.handle(key)) {
        case xnote::tty::EditResult::Save:    this->finishEdit_(this->_editor.text()); break;
        case xnote::tty::EditResult::Cancel:
            this->_editor.wipe();
            if (this->_editReturn && this->_editId.empty()) this->read_(this->_pageId); // after a conflict: the page as it is now
            else this->go_(this->_editReturn ? Screen::Reader : Screen::Pages);
            break;
        case xnote::tty::EditResult::Discard: this->say_(this->tr_("edit.discard"), Tone::Warn); break;
        case xnote::tty::EditResult::Editing: break;
    }
}

void xnote::tty::Tty::settings_(const xnote::tty::Key& key)
{
    const std::size_t last = this->sealedOnShow_() ? 5 : 2; // 3 alias, 4 display name, 5 failure limit
    const std::function<void(int)> change = [this](const int step) {
        if (this->_setting == 0) this->_config.lang = this->_config.lang == xnote::tty::Lang::En ? xnote::tty::Lang::Fr : xnote::tty::Lang::En;
        else if (this->_setting == 1) {
            const int next = (static_cast<int>(this->_config.style) + step + 5) % 5;

            this->_config.style = static_cast<xnote::tty::Style>(next);
        } else if (this->_setting == 2) this->_config.dark = !this->_config.dark;
        else {
            const xnote::tty::Tty::Session* session = this->session_();
            const xnote::install::BaseEntry entry = session != nullptr ? this->_services.catalog->find(session->info.id) : xnote::install::BaseEntry{};

            if (this->_setting == 3) this->startPrompt_(xnote::tty::PromptKind::Alias, entry.alias);
            else if (this->_setting == 4) this->startPrompt_(xnote::tty::PromptKind::Display, entry.displayName);
            else this->startPrompt_(xnote::tty::PromptKind::Failures, entry.maxFailures >= 0 ? std::to_string(entry.maxFailures) : "");
        }
        this->_shown.clear();
    };

    this->_setting = std::min(this->_setting, last);
    switch (key.code) {
        case KeyCode::Up:    this->_setting = this->_setting > 0 ? this->_setting - 1 : 0; break;
        case KeyCode::Down:  this->_setting = std::min<std::size_t>(this->_setting + 1, last); break;
        case KeyCode::Left:  if (this->_setting < 3) change(-1); break;
        case KeyCode::Right:
        case KeyCode::Enter: change(1); break;
        case KeyCode::Help:  this->go_(Screen::Help); break;
        case KeyCode::Escape: this->_screen = this->_before; break;
        case KeyCode::Char:
            if (key.ctrl || key.alt) break;
            if (key.ch == U'q') this->_screen = this->_before;
            else if (key.ch == U'?') this->go_(Screen::Help);
            else if (key.ch == U'j') this->_setting = std::min<std::size_t>(this->_setting + 1, last);
            else if (key.ch == U'k') this->_setting = this->_setting > 0 ? this->_setting - 1 : 0;
            break;
        default: break;
    }
}

void xnote::tty::Tty::mouse_(const xnote::tty::Key& key)
{
    if (this->_screen == Screen::Reader || this->_screen == Screen::Editor) {
        if (key.button == xnote::tty::MOUSE_WHEEL_UP) this->handle(Key{.code = KeyCode::Up});
        else if (key.button == xnote::tty::MOUSE_WHEEL_DOWN) this->handle(Key{.code = KeyCode::Down});
        return;
    }
    const bool list = this->_screen == Screen::Picker || this->_screen == Screen::Pages;

    if (!list) return;
    if (key.button == xnote::tty::MOUSE_WHEEL_UP) {this->key_(Key{.code = KeyCode::Up}); return;}
    if (key.button == xnote::tty::MOUSE_WHEEL_DOWN) {this->key_(Key{.code = KeyCode::Down}); return;}
    if (key.button != xnote::tty::MOUSE_LEFT) return;
    const int row = key.y - 1 - this->_list.y; // the mouse is 1 based
    const int col = key.x - 1;

    if (row < 0 || row >= this->_list.h || col < this->_list.x || col >= this->_list.x + this->_list.w) return;
    const std::size_t index = this->_top + static_cast<std::size_t>(row);
    const std::size_t count = this->_screen == Screen::Picker ? this->_rows.size() : this->visible_().size();

    if (index >= count) return;
    if (this->_pick == index && this->_clickedRow == index) {this->_clickedRow = static_cast<std::size_t>(-1); this->key_(Key{.code = KeyCode::Enter}); return;} // a second click opens
    this->_pick = index;
    this->_clickedRow = index;
}

/* ---------- loop ---------- */

void xnote::tty::Tty::feed(const std::string_view bytes)
{
    std::vector<std::uint8_t> copy(bytes.begin(), bytes.end());

    for (const xnote::tty::Key& key: this->_parser.feed(copy)) {
        if (this->_quit) break;
        this->handle(key);
    }
    xnote::crypto::memory::wipe(copy.data(), copy.size());
    for (const xnote::tty::Key& key: this->_parser.flush()) { // the tests give whole inputs: a lone ESC is a key
        if (this->_quit) break;
        this->handle(key);
    }
}

void xnote::tty::Tty::tick(void)
{
    if (this->_quit) return;
    if (this->_services.beat) this->_services.beat();
    this->wizardPoll_();
    if (this->_services.wiped && this->_services.wiped()) {this->wipeScreen_(); return;}
    if (this->_services.stopped && this->_services.stopped()) {this->_quit = true; return;}
    const xnote::tty::Size size = this->_terminal.size();

    if (!(size == this->_size)) {this->_size = size; this->_shown.clear();}
}

void xnote::tty::Tty::run(void)
{
    this->_terminal.enter();
    try {
        std::array<std::uint8_t, 4096> buffer{}; // a paste is drawn every few kilobytes, not every few lines

        this->_size = this->_terminal.size();
        while (!this->_quit) {
            this->tick();
            if (this->_quit) break;
            this->draw();
            this->present_(false);
            const std::size_t n = this->_terminal.read(buffer, this->_parser.pending() ? ESCAPE_WAIT_MS : READ_SLICE_MS);

            if (n == xnote::tty::ITerminal::END) {this->_quit = true; break;}
            if (n > 0) {
                for (const xnote::tty::Key& key: this->_parser.feed(std::span<const std::uint8_t>(buffer.data(), n))) {
                    if (this->_quit) break;
                    this->handle(key);
                }
                xnote::crypto::memory::wipe(buffer.data(), buffer.size());
            } else if (this->_parser.pending()) {
                for (const xnote::tty::Key& key: this->_parser.flush()) {
                    if (this->_quit) break;
                    this->handle(key);
                }
            }
        }
    } catch (...) {
        this->_terminal.leave();
        throw;
    }
    this->_terminal.leave();
}
