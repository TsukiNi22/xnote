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
##  @file Tty-install.cpp

File Description:
##  Screens of the terminal UI over the install services: the wizard, the discovery, the listing settings of a base, the base shared with the web UI
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/install/Levels.hpp"
#include "xnote/tty/term/Text.hpp"
#include "xnote/tty/Strings.hpp"
#include "xnote/tty/Tty.hpp"
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <span>

using xnote::tty::Key;
using xnote::tty::KeyCode;
using xnote::tty::Screen;
using xnote::tty::Tone;
using xnote::tty::WizardStep;

static constexpr std::size_t PASSPHRASE_MAX = 1024; // bytes
static constexpr std::size_t PASSPHRASE_MIN = 8; // characters the wizard asks for, as the web one
static constexpr std::size_t NAME_MAX = 128; // bytes

/* ---------- secrets ---------- */

void xnote::tty::Tty::typeSecret_(const xnote::tty::Key& key, xnote::crypto::SecureBuffer& buffer, std::size_t& chars)
{
    if (key.code == KeyCode::Backspace) {
        std::size_t size = buffer.size();

        if (size == 0) return;
        while (size > 1 && (buffer[size - 1] & 0xC0U) == 0x80U) size--; // back to the lead byte
        buffer.resize(size - 1);
        chars--;
        return;
    }
    if (key.code != KeyCode::Char) return;
    if (key.ctrl || key.alt) {
        if (key.ctrl && key.ch == U'u') {buffer.resize(0); chars = 0;}
        return;
    }
    std::uint8_t bytes[4] = {0, 0, 0, 0};
    std::size_t n = 0;
    const char32_t ch = key.ch;

    if (ch < 0x80) {bytes[0] = static_cast<std::uint8_t>(ch); n = 1;}
    else if (ch < 0x800) {bytes[0] = static_cast<std::uint8_t>(0xC0 | (ch >> 6)); bytes[1] = static_cast<std::uint8_t>(0x80 | (ch & 0x3F)); n = 2;}
    else if (ch < 0x10000) {bytes[0] = static_cast<std::uint8_t>(0xE0 | (ch >> 12)); bytes[1] = static_cast<std::uint8_t>(0x80 | ((ch >> 6) & 0x3F)); bytes[2] = static_cast<std::uint8_t>(0x80 | (ch & 0x3F)); n = 3;}
    else {bytes[0] = static_cast<std::uint8_t>(0xF0 | (ch >> 18)); bytes[1] = static_cast<std::uint8_t>(0x80 | ((ch >> 12) & 0x3F)); bytes[2] = static_cast<std::uint8_t>(0x80 | ((ch >> 6) & 0x3F)); bytes[3] = static_cast<std::uint8_t>(0x80 | (ch & 0x3F)); n = 4;}
    if (buffer.size() + n <= PASSPHRASE_MAX) {
        buffer.append(std::span<const std::uint8_t>(bytes, n));
        chars++;
    }
    xnote::crypto::memory::wipe(bytes, sizeof(bytes));
}

/* ---------- the base shared with the web UI ---------- */

void xnote::tty::Tty::joinShared_(const std::string& id)
{
    std::optional<xnote::tty::Held> held;

    if (this->_services.shared) held = this->_services.shared(id);
    if (!held.has_value() || held->store == nullptr) {this->say_(this->tr_("picker.elsewhere"), Tone::Warn); return;}

    xnote::tty::Tty::Session session;

    session.info = held->info;
    session.store = held->store;
    session.catalog = true; // locked through the catalog and the API: the web UI sees it
    this->_sessions[id] = session;
    this->say_(this->tr_("picker.joined"), Tone::Info);
    this->openSession_(id);
}

bool xnote::tty::Tty::sealedOnShow_(void)
{
    const xnote::tty::Tty::Session* session = this->session_();

    return session != nullptr && session->catalog && this->_services.catalog != nullptr && !this->_services.mainRole && xnote::install::Levels::encrypted(session->info.level) && !session->info.readOnly;
}

/* ---------- prompt: one line typed ---------- */

void xnote::tty::Tty::startPrompt_(const xnote::tty::PromptKind kind, const std::string& initial)
{
    this->_promptKind = kind;
    this->_promptText = initial;
    this->_promptBack = this->_screen == Screen::Prompt ? this->_promptBack : this->_screen;
    this->go_(Screen::Prompt);
}

void xnote::tty::Tty::promptKey_(const xnote::tty::Key& key)
{
    switch (key.code) {
        case KeyCode::Escape:
            this->_promptText.clear();
            this->_screen = this->_promptBack;
            break;
        case KeyCode::Enter: this->submitPrompt_(); break;
        case KeyCode::Backspace:
            while (!this->_promptText.empty() && (static_cast<unsigned char>(this->_promptText.back()) & 0xC0U) == 0x80U) this->_promptText.pop_back();
            if (!this->_promptText.empty()) this->_promptText.pop_back();
            break;
        case KeyCode::Char:
            if (!key.ctrl && !key.alt && this->_promptText.size() < 4096) xnote::tty::text::encode(key.ch, this->_promptText);
            break;
        default: break;
    }
}

void xnote::tty::Tty::submitPrompt_(void)
{
    const std::string text = this->_promptText;
    const xnote::tty::Screen back = this->_promptBack;

    if (this->_services.catalog == nullptr) return;
    try {
        if (this->_promptKind == xnote::tty::PromptKind::Scan) {
            if (text.empty()) return;

            const std::vector<xnote::install::BaseEntry> found = this->_services.catalog->scan({std::filesystem::path(std::u8string(text.begin(), text.end()))}); // the same service as POST /bases/scan

            this->_screen = back;
            this->refresh_();
            this->say_(this->tr_("prompt.scanned", {{"n", std::to_string(found.size())}}), Tone::Ok);
        } else {
            xnote::install::ListingChange change;
            const std::string id = this->_current;

            if (this->_promptKind == xnote::tty::PromptKind::Alias) change.alias = text;
            else if (this->_promptKind == xnote::tty::PromptKind::Display) {
                change.displayName = text; // empty removes it
                change.displayNameAck = true; // the clear text name is the user's choice, said by the screen
            } else {
                int limit = 0;
                const std::from_chars_result result = std::from_chars(text.data(), text.data() + text.size(), limit);

                if (text.empty() || result.ec != std::errc() || result.ptr != text.data() + text.size() || limit < 0 || limit > 50) {this->say_(this->tr_("prompt.invalid"), Tone::Warn); return;}
                change.maxFailures = limit;
            }
            (void)this->_services.catalog->setListing(id, change); // the same service as PUT /bases/{b}/settings
            this->_screen = back;
            this->refresh_();
            for (auto& [key, session]: this->_sessions)
                if (key == id) {
                    const xnote::install::BaseEntry entry = this->_services.catalog->find(id);

                    session.info.alias = entry.alias;
                    session.info.displayName = entry.displayName;
                }
            this->say_(this->tr_("settings.saved"), Tone::Ok);
        }
    } catch (const utils::exception::IException& e) {
        this->say_(e.what(), Tone::Danger);
    }
}

void xnote::tty::Tty::drawPrompt_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect)
{
    static const char* NAMES[] = {"prompt.scan", "prompt.alias", "prompt.display", "prompt.failures"};
    const xnote::tty::Rect inner = painter.panel(this->_grid, rect, this->tr_("prompt.title"));
    const std::string label = this->tr_(NAMES[static_cast<int>(this->_promptKind)]) + ": ";
    int y = inner.y;

    painter.text(this->_grid, inner.x, y, inner.w, label + this->_promptText, Tone::Normal);
    painter.cursor(this->_grid, inner.x + std::min(xnote::tty::text::cells(label + this->_promptText), std::max(inner.w - 1, 0)), y);
    y += 2;
    for (const std::string& line: xnote::tty::text::wrap(this->tr_(this->_promptKind == xnote::tty::PromptKind::Display ? "prompt.display.hint": "prompt.hint"), inner.w)) {
        if (y >= inner.y + inner.h) break;
        painter.text(this->_grid, inner.x, y++, inner.w, line, Tone::Normal, true);
    }
}

/* ---------- wizard ---------- */

namespace {

// UTF-8 text of a path (std::u8string is not a std::string)
std::string u8(const std::filesystem::path& path)
{
    const std::u8string text = path.u8string();

    return std::string(text.begin(), text.end());
}

std::string megabytes(const std::uint64_t bytes)
{
    return std::to_string(bytes / (1024ULL * 1024ULL * 1024ULL)) + " GiB";
}

} // namespace

void xnote::tty::Tty::startWizard_(void)
{
    if (this->_services.wizard == nullptr || this->_services.targets == nullptr) return;
    if (this->_wstep == WizardStep::Running) {this->go_(Screen::Wizard); return;}
    this->_wplaces.clear();
    this->_wkinds.clear();
    try {
        for (const xnote::install::FolderTarget& folder: this->_services.targets->folders()) {
            if (!folder.writable) continue;
            this->_wplaces.push_back({folder.path, u8(folder.path) + (folder.bases > 0 ? "  (" + std::to_string(folder.bases) + ")" : "")});
            this->_wkinds.push_back("folder");
        }
        for (const xnote::install::RemovableDrive& drive: this->_services.targets->removable()) {
            if (!drive.writable) continue;
            this->_wplaces.push_back({drive.path, (drive.label.empty() ? drive.device : drive.label) + "  " + u8(drive.path) + "  " + megabytes(drive.freeBytes) + " " + this->tr_("wizard.free")});
            this->_wkinds.push_back("removable");
        }
    } catch (const utils::exception::IException& e) {
        this->say_(e.what(), Tone::Danger);
    }
    this->_wstep = WizardStep::Target;
    this->_wpick = 0;
    this->_wos.reset();
    this->_wname.clear();
    this->_wwarn.clear();
    this->_pass.clear();
    this->_pass.reserve(PASSPHRASE_MAX);
    this->_passChars = 0;
    this->_pass2.clear();
    this->_pass2Chars = 0;
    this->go_(Screen::Wizard);
}

// The list of the step that follows the one answered
static void list_for(const xnote::tty::Tty& tty, std::vector<std::pair<std::filesystem::path, std::string>>& places, std::vector<std::string>& kinds, const WizardStep step, const xnote::install::Payload& payload, const std::function<std::string(const std::string&)>& tr)
{
    (void)tty;
    places.clear();
    kinds.clear();
    const std::function<void(const std::string&, const std::string&)> add = [&](const std::string& kind, const std::string& label) {places.push_back({{}, label}); kinds.push_back(kind);};

    if (step == WizardStep::Os) {
        if (!payload.linuxBinary.empty() && !payload.windowsBinary.empty()) add("both", tr("wizard.os.both"));
        if (!payload.linuxBinary.empty()) add("linux", tr("wizard.os.linux"));
        if (!payload.windowsBinary.empty()) add("windows", tr("wizard.os.windows"));
    } else if (step == WizardStep::Mode) {
        add("notebook", tr("picker.mode.notebook"));
        add("profiler", tr("picker.mode.profiler"));
        add("vault", tr("picker.mode.vault"));
    } else if (step == WizardStep::Preset) {
        add("open", tr("level.0") + " · " + tr("wizard.preset.open"));
        add("restricted", tr("level.3") + " · " + tr("wizard.preset.restricted"));
    }
}

void xnote::tty::Tty::wizardNext_(void)
{
    const std::function<std::string(const std::string&)> tr = [this](const std::string& key) {return this->tr_(key);};
    const xnote::install::Payload payload = this->_services.targets->payload();
    const std::function<void(const WizardStep)> prepare = [&](const WizardStep step) {
        list_for(*this, this->_wplaces, this->_wkinds, step, payload, tr);
        this->_wpick = 0;
        this->_wstep = step;
    };

    switch (this->_wstep) {
        case WizardStep::Target:
            if (this->_wpick >= this->_wplaces.size()) {this->say_(this->tr_("wizard.notarget"), Tone::Warn); return;}
            this->_wtarget = this->_wplaces[this->_wpick].first;
            this->_wkind = this->_wkinds[this->_wpick];
            prepare(WizardStep::Os);
            if (this->_wplaces.size() <= 1) { // one binary only: nothing to ask
                this->_wos.reset();
                prepare(WizardStep::Mode);
            }
            break;
        case WizardStep::Os:
            if (this->_wpick >= this->_wkinds.size()) return;
            this->_wos = this->_wkinds[this->_wpick] == "linux" ? xnote::install::TargetOs::Linux : (this->_wkinds[this->_wpick] == "windows" ? xnote::install::TargetOs::Windows : xnote::install::TargetOs::Both);
            prepare(WizardStep::Mode);
            break;
        case WizardStep::Mode:
            if (this->_wpick >= this->_wkinds.size()) return;
            this->_wmode = this->_wkinds[this->_wpick];
            if (this->_wmode == "profiler") prepare(WizardStep::Preset); // a Notebook is always Open, a Vault is encrypted at least: only a Profiler has the choice
            else {
                this->_wpreset = this->_wmode == "vault" ? "restricted" : "open";
                this->_wstep = WizardStep::Name;
            }
            break;
        case WizardStep::Preset:
            if (this->_wpick >= this->_wkinds.size()) return;
            this->_wpreset = this->_wkinds[this->_wpick];
            this->_wstep = WizardStep::Name;
            break;
        case WizardStep::Name:
            if (this->_wname.empty()) {this->say_(this->tr_("wizard.noname"), Tone::Warn); return;}
            if (this->_wpreset == "restricted") {
                this->_pass.clear();
                this->_pass.reserve(PASSPHRASE_MAX);
                this->_passChars = 0;
                this->_wstep = WizardStep::Pass;
                break;
            }
            this->_wstep = WizardStep::Confirm; // Open: no secret, the plan next
            _fallthrough;
        case WizardStep::Confirm:
            if (this->_wpreset == "restricted") {
                const bool same = this->_pass.equals(this->_pass2);

                this->_pass2.clear();
                this->_pass2Chars = 0;
                if (!same) { // both are typed again
                    this->_pass.clear();
                    this->_pass.reserve(PASSPHRASE_MAX);
                    this->_passChars = 0;
                    this->_wstep = WizardStep::Pass;
                    this->say_(this->tr_("wizard.mismatch"), Tone::Danger);
                    return;
                }
            }
            try { // nothing is written before the check passes (the same as POST /install/check)
                xnote::install::WizardRequest request;

                request.target = this->_wtarget;
                request.targetKind = this->_wkind;
                request.os = this->_wos;
                request.base.mode = this->_wmode;
                request.base.preset = this->_wpreset;
                request.base.name = this->_wname;
                request.base.hasPassphrase = this->_wpreset == "restricted";
                const xnote::install::WizardPlan plan = this->_services.wizard->check(request);

                this->_wwarn.clear();
                for (const xnote::install::WizardWarning& warning: plan.warnings) this->_wwarn += (this->_wwarn.empty() ? "" : " · ") + this->tr_("wizard.warn." + warning.code);
                this->_wtarget = plan.target;
                this->_wstep = WizardStep::Summary;
            } catch (const utils::exception::IException& e) {
                this->say_(e.what(), Tone::Danger);
                this->_wstep = WizardStep::Name;
            }
            break;
        case WizardStep::Pass:
            if (this->_passChars < PASSPHRASE_MIN) {this->say_(this->tr_("wizard.short", {{"n", std::to_string(PASSPHRASE_MIN)}}), Tone::Warn); return;}
            this->_pass2.clear();
            this->_pass2.reserve(PASSPHRASE_MAX);
            this->_pass2Chars = 0;
            this->_wstep = WizardStep::Confirm;
            break;
        case WizardStep::Summary: this->wizardRun_(); break;
        case WizardStep::Running: break;
        case WizardStep::Done:
            try {
                xnote::install::Wizard::launch(this->_job->result); // the copy starts on its own (own session, own port)
                this->go_(Screen::Picker);
                this->say_(this->tr_("wizard.launched"), Tone::Ok);
            } catch (const utils::exception::IException& e) {
                this->say_(e.what(), Tone::Danger);
            }
            break;
    }
}

void xnote::tty::Tty::wizardRun_(void)
{
    xnote::install::WizardRequest request;
    const std::shared_ptr<xnote::tty::Tty::Job> job = std::make_shared<xnote::tty::Tty::Job>();

    request.target = this->_wtarget;
    request.targetKind = this->_wkind;
    request.os = this->_wos;
    request.base.mode = this->_wmode;
    request.base.preset = this->_wpreset;
    request.base.name = this->_wname;
    request.base.hasPassphrase = this->_wpreset == "restricted";
    this->_job = job;
    this->_wstep = WizardStep::Running;
    xnote::install::Wizard* wizard = this->_services.wizard;
    const bool secret = request.base.hasPassphrase;

    // The passphrase stays in _pass (SecureBuffer) until the run ends: the thread only reads it
    this->_jobThread = std::jthread([wizard, job, request, secret, this]() {
        try {
            xnote::install::WizardResult result = wizard->run(request, secret ? &this->_pass : nullptr, nullptr, [job](const std::string& stage, const int progress) {
                std::lock_guard<std::mutex> lock(job->lock);

                job->stage = stage;
                job->progress = progress;
            });
            std::lock_guard<std::mutex> lock(job->lock);

            job->result = std::move(result);
            job->done = true;
        } catch (const utils::exception::IException& e) {
            std::lock_guard<std::mutex> lock(job->lock);

            job->error = e.what();
            job->done = true;
        } catch (...) {
            std::lock_guard<std::mutex> lock(job->lock);

            job->error = "install failed";
            job->done = true;
        }
    });
}

void xnote::tty::Tty::wizardPoll_(void)
{
    if (this->_wstep != WizardStep::Running || this->_job == nullptr) return;

    bool done = false;
    std::string error;
    {
        std::lock_guard<std::mutex> lock(this->_job->lock);

        done = this->_job->done;
        error = this->_job->error;
    }
    if (!done) return;
    if (this->_jobThread.joinable()) this->_jobThread.join();
    this->_pass.clear(); // the secret is wiped as soon as the run ended
    this->_pass.reserve(PASSPHRASE_MAX);
    this->_passChars = 0;
    if (!error.empty()) {
        this->_wstep = WizardStep::Summary;
        this->say_(this->tr_("wizard.failed", {{"why", error}}), Tone::Danger);
        return;
    }
    this->_wstep = WizardStep::Done;
}

void xnote::tty::Tty::wizardKey_(const xnote::tty::Key& key)
{
    const bool listStep = this->_wstep == WizardStep::Target || this->_wstep == WizardStep::Os || this->_wstep == WizardStep::Mode || this->_wstep == WizardStep::Preset;

    if (this->_wstep == WizardStep::Running) return; // the run cannot be stopped half way: it ends or fails on its own
    if (key.code == KeyCode::Escape) {
        if (this->_wstep == WizardStep::Target || this->_wstep == WizardStep::Done) {
            this->_pass.clear();
            this->_pass.reserve(PASSPHRASE_MAX);
            this->_passChars = 0;
            this->refresh_();
            this->go_(Screen::Picker);
            if (this->_wstep == WizardStep::Done) this->_wstep = WizardStep::Target;
            return;
        }
        this->_pass2.clear();
        this->_pass2Chars = 0;
        if (this->_wstep == WizardStep::Summary) this->_wstep = this->_wpreset == "restricted" ? WizardStep::Pass : WizardStep::Name;
        else if (this->_wstep == WizardStep::Name) this->_wstep = this->_wmode == "profiler" ? WizardStep::Preset : WizardStep::Mode;
        else this->_wstep = static_cast<WizardStep>(static_cast<int>(this->_wstep) - 1);
        if (this->_wstep == WizardStep::Pass) {this->_pass.clear(); this->_pass.reserve(PASSPHRASE_MAX); this->_passChars = 0;}
        if (this->_wstep == WizardStep::Os || this->_wstep == WizardStep::Mode || this->_wstep == WizardStep::Preset) {
            const xnote::install::Payload payload = this->_services.targets->payload();

            list_for(*this, this->_wplaces, this->_wkinds, this->_wstep, payload, [this](const std::string& k) {return this->tr_(k);});
            this->_wpick = 0;
            if (this->_wstep == WizardStep::Os && this->_wplaces.size() <= 1) this->_wstep = WizardStep::Target; // the step was skipped
        }
        if (this->_wstep == WizardStep::Target) this->startWizard_();
        return;
    }
    if (listStep) {
        if (key.code == KeyCode::Up || (key.code == KeyCode::Char && key.ch == U'k')) this->move_(-1, this->_wplaces.size(), this->_wpick);
        else if (key.code == KeyCode::Down || (key.code == KeyCode::Char && key.ch == U'j')) this->move_(1, this->_wplaces.size(), this->_wpick);
        else if (key.code == KeyCode::Enter) this->wizardNext_();
        return;
    }
    if (key.code == KeyCode::Enter) {this->wizardNext_(); return;}
    if (this->_wstep == WizardStep::Name) {
        if (key.code == KeyCode::Backspace) {
            while (!this->_wname.empty() && (static_cast<unsigned char>(this->_wname.back()) & 0xC0U) == 0x80U) this->_wname.pop_back();
            if (!this->_wname.empty()) this->_wname.pop_back();
        } else if (key.code == KeyCode::Char && !key.ctrl && !key.alt && this->_wname.size() < NAME_MAX) xnote::tty::text::encode(key.ch, this->_wname);
    } else if (this->_wstep == WizardStep::Pass) this->typeSecret_(key, this->_pass, this->_passChars);
    else if (this->_wstep == WizardStep::Confirm) this->typeSecret_(key, this->_pass2, this->_pass2Chars);
}

void xnote::tty::Tty::drawWizard_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect)
{
    static const char* TITLES[] = {"wizard.step.target", "wizard.step.os", "wizard.step.mode", "wizard.step.preset", "wizard.step.name", "wizard.step.pass", "wizard.step.confirm", "wizard.step.summary", "wizard.step.running", "wizard.step.done"};
    const xnote::tty::Rect inner = painter.panel(this->_grid, rect, this->tr_(TITLES[static_cast<int>(this->_wstep)]));
    int y = inner.y;
    const std::function<void(const std::string&, const Tone, const bool)> say = [&](const std::string& text, const Tone tone, const bool muted) {
        for (const std::string& line: xnote::tty::text::wrap(text, inner.w)) {
            if (y >= inner.y + inner.h) return;
            painter.text(this->_grid, inner.x, y++, inner.w, line, tone, muted);
        }
    };
    const std::function<void(const std::string&, const std::size_t)> dots = [&](const std::string& label, const std::size_t chars) {
        painter.text(this->_grid, inner.x, y, inner.w, label + ": ", Tone::Normal, true);
        const int promptCells = xnote::tty::text::cells(label + ": ");
        const int shown = static_cast<int>(std::min<std::size_t>(chars, static_cast<std::size_t>(std::max(inner.w - promptCells - 1, 0))));

        for (int i = 0; i < shown; i++) this->_grid.text(inner.x + promptCells + i, y, "•", this->_grid.at(inner.x, y).attr); // one dot per character, nothing else
        painter.cursor(this->_grid, inner.x + promptCells + shown, y);
        y += 2;
    };

    switch (this->_wstep) {
        case WizardStep::Target:
        case WizardStep::Os:
        case WizardStep::Mode:
        case WizardStep::Preset:
            if (this->_wplaces.empty()) {say(this->tr_("wizard.notarget"), Tone::Warn, false); break;}
            for (std::size_t i = 0; i < this->_wplaces.size() && y < inner.y + inner.h; i++) painter.row(this->_grid, inner.x, y++, inner.w, this->_wplaces[i].second, "", i == this->_wpick);
            break;
        case WizardStep::Name:
            painter.text(this->_grid, inner.x, y, inner.w, this->tr_("wizard.name.prompt") + ": " + this->_wname, Tone::Normal);
            painter.cursor(this->_grid, inner.x + std::min(xnote::tty::text::cells(this->tr_("wizard.name.prompt") + ": " + this->_wname), std::max(inner.w - 1, 0)), y);
            break;
        case WizardStep::Pass:
            dots(this->tr_("unlock.prompt"), this->_passChars);
            say(this->tr_("wizard.pass.hint", {{"n", std::to_string(PASSPHRASE_MIN)}}), Tone::Normal, true);
            break;
        case WizardStep::Confirm:
            dots(this->tr_("wizard.confirm.prompt"), this->_pass2Chars);
            break;
        case WizardStep::Summary:
            say(this->tr_("wizard.sum.target") + ": " + u8(this->_wtarget), Tone::Normal, false);
            say(this->tr_("settings.mode") + ": " + this->tr_("picker.mode." + this->_wmode) + " · " + this->tr_("settings.level") + ": " + this->tr_(this->_wpreset == "restricted" ? "level.3" : "level.0"), Tone::Normal, false);
            say(this->tr_("wizard.name.prompt") + ": " + this->_wname, Tone::Normal, false);
            if (!this->_wwarn.empty()) say(this->_wwarn, Tone::Warn, false);
            y++;
            say(this->tr_("wizard.sum.hint"), Tone::Normal, true);
            break;
        case WizardStep::Running: {
            std::string stage;
            int progress = 0;

            if (this->_job != nullptr) {
                std::lock_guard<std::mutex> lock(this->_job->lock);

                stage = this->_job->stage;
                progress = this->_job->progress;
            }
            say(this->tr_("wizard.running", {{"stage", this->tr_("wizard.stage." + stage)}, {"n", std::to_string(progress)}}), Tone::Info, false);
            break;
        }
        case WizardStep::Done:
            say(this->tr_("wizard.done", {{"path", u8(this->_wtarget)}}), Tone::Ok, false);
            say(this->tr_("wizard.done.hint"), Tone::Normal, true);
            break;
    }
}
