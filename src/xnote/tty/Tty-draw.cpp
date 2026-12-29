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
##  @file Tty-draw.cpp

File Description:
##  The terminal UI: how each screen is drawn on the grid, and how the grid reaches the terminal
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/term/Text.hpp"
#include "xnote/tty/Strings.hpp"
#include "xnote/tty/Tty.hpp"
#include <algorithm>

using xnote::tty::Screen;
using xnote::tty::Tone;
using xnote::tty::WizardStep;

static constexpr int MIN_COLS = 40;
static constexpr int MIN_ROWS = 10;
static constexpr int TITLE_ROWS_MIN = 16; // below this many rows the title is one line

// The " · " items of a help text stay whole on their line: their spaces do not break, and the dot follows its item
static std::string unbroken(const std::string& text, const int max)
{
    static constexpr std::string_view DOT = " \u00b7 ";
    static constexpr std::string_view HARD = "\u00a0";
    std::string out;
    std::size_t from = 0;

    if (text.find(DOT) == std::string::npos) return text; // a sentence
    while (from < text.size()) {
        const std::size_t dot = text.find(DOT, from);
        std::string item = text.substr(from, dot == std::string::npos ? std::string::npos : dot - from);

        if (xnote::tty::text::cells(item) <= max - 2) {
            for (std::size_t at = item.find(' '); at != std::string::npos; at = item.find(' ', at + HARD.size())) item.replace(at, 1, HARD);
        }
        out += item;
        if (dot == std::string::npos) break;
        out += std::string(HARD) + "\u00b7 ";
        from = dot + DOT.size();
    }
    return out;
}

std::string xnote::tty::Tty::label_(void) const
{
    const auto it = this->_sessions.find(this->_current);

    if (it == this->_sessions.end()) return "";
    const xnote::api::BaseInfo& info = it->second.info;

    return !info.displayName.empty() ? info.displayName : (!info.alias.empty() ? info.alias : info.id);
}

std::vector<xnote::tty::Hint> xnote::tty::Tty::hints_(void) const
{
    const std::function<std::string(const std::string&)> k = [this](const std::string& key) {return this->tr_(key);};

    switch (this->_screen) {
        case Screen::Picker:   return {{"Enter", k("k.open")}, {"Up Down", k("k.move")}, {"s", k("k.settings")}, {"?", k("k.help")}, {"q", k("k.quit")}};
        case Screen::Unlock:   return {{"Enter", k("k.unlock")}, {"Esc", k("k.cancel")}};
        case Screen::Pages:
            if (this->_filtering) return {{"Enter", k("k.keep")}, {"Esc", k("k.clear")}};
            return {{"Enter", k("k.open")}, {"n", k("k.new")}, {"/", k("k.search")}, {"l", k("k.lock")}, {"b", k("k.bases")}, {"s", k("k.settings")}, {"?", k("k.help")}, {"q", k("k.quit")}};
        case Screen::Reader:   return {{"Esc", k("k.back")}, {"e", k("k.edit")}, {"Up Down", k("k.scroll")}, {"?", k("k.help")}, {"q", k("k.quit")}};
        case Screen::Editor:   return {{"Ctrl+S", k("k.save")}, {"Esc", k("k.cancel")}};
        case Screen::Settings: return {{"Enter", k("k.change")}, {"Esc", k("k.back")}, {"Up Down", k("k.move")}};
        case Screen::Help:     return {{"Esc", k("k.back")}};
        case Screen::Prompt:   return {{"Enter", k("k.save")}, {"Esc", k("k.cancel")}};
        case Screen::Wizard:
            if (this->_wstep == WizardStep::Running) return {};
            if (this->_wstep == WizardStep::Done) return {{"Enter", k("k.launch")}, {"Esc", k("k.back")}};
            return {{"Enter", k("k.next")}, {"Esc", k("k.back")}, {"Up Down", k("k.move")}};
    }
    return {};
}

void xnote::tty::Tty::draw(void)
{
    const xnote::tty::Painter painter(this->_config.style, this->_config.dark, this->mono_());
    const int cols = this->_size.cols;
    const int rows = this->_size.rows;

    this->_grid.resize(cols, rows);
    painter.background(this->_grid);
    if (cols < MIN_COLS || rows < MIN_ROWS) {
        painter.text(this->_grid, 0, 0, cols, this->tr_("toosmall", {{"w", std::to_string(MIN_COLS)}, {"h", std::to_string(MIN_ROWS)}}), Tone::Warn);
        return;
    }
    std::string title = this->tr_("title");
    std::string info;

    switch (this->_screen) {
        case Screen::Picker:   info = this->tr_("picker.sub"); break;
        case Screen::Unlock:   info = this->tr_("unlock.title"); break;
        case Screen::Pages:    info = this->label_() + " · " + this->tr_("pages.sub", {{"n", std::to_string(this->_pages.size())}}); break;
        case Screen::Reader:   info = this->label_(); break;
        case Screen::Editor:   info = this->label_() + " · " + this->tr_("edit.title"); break;
        case Screen::Settings: info = this->tr_("settings.sub"); break;
        case Screen::Help:     info = this->tr_("help.sub"); break;
        case Screen::Wizard:   info = this->tr_("wizard.title"); break;
        case Screen::Prompt:   info = this->tr_("prompt.title"); break;
    }
    int y = 0;

    if (rows >= TITLE_ROWS_MIN) y = painter.title(this->_grid, y, title, info);
    else {
        painter.text(this->_grid, 1, 0, cols - 2, title + " · " + info, Tone::Normal, true);
        y = 1;
    }
    const bool hasMessage = this->_message.has_value();
    const int bottom = rows - 1 - (hasMessage ? 1 : 0);

    if (hasMessage) painter.message(this->_grid, 1, rows - 2, cols - 2, this->_message->text, this->_message->tone);
    painter.keys(this->_grid, rows - 1, this->hints_());
    this->body_(painter, {1, y, cols - 2, bottom - y});
}

void xnote::tty::Tty::body_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect)
{
    switch (this->_screen) {
        case Screen::Picker:   this->drawPicker_(painter, rect); break;
        case Screen::Unlock:   this->drawUnlock_(painter, rect); break;
        case Screen::Pages:    this->drawPages_(painter, rect); break;
        case Screen::Reader:   this->drawReader_(painter, rect); break;
        case Screen::Editor:   this->drawEditor_(painter, rect); break;
        case Screen::Settings: this->drawSettings_(painter, rect); break;
        case Screen::Help:     this->drawHelp_(painter, rect); break;
        case Screen::Wizard:   this->drawWizard_(painter, rect); break;
        case Screen::Prompt:   this->drawPrompt_(painter, rect); break;
    }
}

// Keeps `pick` inside the window of `height` rows that starts at `top`
static void follow(std::size_t& top, const std::size_t pick, const std::size_t height)
{
    if (height == 0) return;
    if (pick < top) top = pick;
    if (pick >= top + height) top = pick - height + 1;
}

void xnote::tty::Tty::drawPicker_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect)
{
    const xnote::tty::Rect inner = painter.panel(this->_grid, rect, this->tr_("picker.title"));

    if (this->_rows.empty()) {
        int y = inner.y;

        for (const std::string& line: xnote::tty::text::wrap(this->tr_("picker.empty"), inner.w)) {
            if (y >= inner.y + inner.h) break;
            painter.text(this->_grid, inner.x, y++, inner.w, line, Tone::Normal, true);
        }
        this->_list = {0, 0, 0, 0};
        return;
    }
    const std::size_t height = static_cast<std::size_t>(std::max(inner.h, 1));

    follow(this->_top, this->_pick, height);
    this->_list = {inner.x, inner.y, inner.w, static_cast<int>(std::min(height, this->_rows.size() - this->_top))};
    for (std::size_t j = 0; j < height && this->_top + j < this->_rows.size(); j++) {
        const xnote::tty::Tty::Row& row = this->_rows[this->_top + j];
        static const char* STATES[] = {"picker.state.open", "picker.state.locked", "picker.state.unlocked", "picker.state.refused"};
        const std::string mode = row.mode.empty() ? "" : this->tr_("picker.mode." + row.mode);
        const std::string level = this->tr_("level." + std::to_string(row.level));
        const std::string right = row.state == 0 && row.level == 0 ? level : this->tr_(STATES[row.state]) + " · " + level; // "OPEN · Open" says it twice
        const Tone tone = row.state == 3 ? Tone::Warn : Tone::Normal;

        painter.row(this->_grid, inner.x, inner.y + static_cast<int>(j), inner.w, row.name + (mode.empty() ? "" : "  (" + mode + ")"), right, this->_top + j == this->_pick, tone);
    }
}

void xnote::tty::Tty::drawUnlock_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect)
{
    const xnote::tty::Rect inner = painter.panel(this->_grid, rect, this->tr_("unlock.title"));
    const auto it = std::find_if(this->_rows.begin(), this->_rows.end(), [this](const xnote::tty::Tty::Row& row) {return row.id == this->_target;});
    int y = inner.y;

    if (it != this->_rows.end()) painter.text(this->_grid, inner.x, y, inner.w, it->name + "  ·  " + this->tr_("level." + std::to_string(it->level)), Tone::Normal);
    y += 2;
    const std::string prompt = this->tr_("unlock.prompt") + ": ";
    const int promptCells = xnote::tty::text::cells(prompt);

    painter.text(this->_grid, inner.x, y, inner.w, prompt, Tone::Normal, true);
    // One dot per typed character: nothing of the passphrase itself, not even its length beyond the count
    const int shown = static_cast<int>(std::min<std::size_t>(this->_passChars, static_cast<std::size_t>(std::max(inner.w - promptCells - 1, 0))));

    for (int i = 0; i < shown; i++) this->_grid.text(inner.x + promptCells + i, y, "•", this->_grid.at(inner.x, y).attr);
    painter.cursor(this->_grid, inner.x + promptCells + shown, y);
    y += 2;
    if (this->_unlocking) {painter.text(this->_grid, inner.x, y, inner.w, this->tr_("unlock.busy"), Tone::Info); return;}
    for (const std::string& line: xnote::tty::text::wrap(this->tr_("unlock.hint"), inner.w)) {
        if (y >= inner.y + inner.h) break;
        painter.text(this->_grid, inner.x, y++, inner.w, line, Tone::Normal, true);
    }
}

void xnote::tty::Tty::drawPages_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect)
{
    const xnote::tty::Rect inner = painter.panel(this->_grid, rect, this->tr_("pages.title"));
    const std::vector<std::size_t> shown = this->visible_();
    int y = inner.y;
    int height = inner.h;

    if (this->_filtering || !this->_filter.empty()) {
        painter.text(this->_grid, inner.x, y, inner.w, this->tr_("pages.filter") + ": " + this->_filter, Tone::Info);
        if (this->_filtering) painter.cursor(this->_grid, inner.x + xnote::tty::text::cells(this->tr_("pages.filter") + ": " + this->_filter), y);
        y++;
        height--;
    }
    if (shown.empty()) {
        const std::string text = this->_pages.empty() ? this->tr_("pages.none") : this->tr_("pages.nomatch");

        for (const std::string& line: xnote::tty::text::wrap(text, inner.w)) {
            if (y >= inner.y + inner.h) break;
            painter.text(this->_grid, inner.x, y++, inner.w, line, Tone::Normal, true);
        }
        this->_list = {0, 0, 0, 0};
        return;
    }
    follow(this->_top, this->_pick, static_cast<std::size_t>(std::max(height, 1)));
    this->_list = {inner.x, y, inner.w, static_cast<int>(std::min<std::size_t>(static_cast<std::size_t>(std::max(height, 1)), shown.size() - this->_top))};
    for (int j = 0; j < height && this->_top + static_cast<std::size_t>(j) < shown.size(); j++) {
        const xnote::tty::Tty::PageRow& page = this->_pages[shown[this->_top + static_cast<std::size_t>(j)]];

        painter.row(this->_grid, inner.x, y + j, inner.w, page.title, page.folder, this->_top + static_cast<std::size_t>(j) == this->_pick);
    }
}

void xnote::tty::Tty::drawReader_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect)
{
    std::string title = this->tr_("reader.untitled");

    for (const xnote::tty::Tty::PageRow& page: this->_pages)
        if (page.id == this->_pageId) title = page.title;
    const xnote::tty::Rect inner = painter.panel(this->_grid, rect, title);

    if (this->_wrappedWidth != inner.w || (this->_wrapped.empty() && !this->_body.empty())) {
        this->_wrapped = xnote::tty::text::wrap(this->_body, inner.w);
        this->_wrappedWidth = inner.w;
    }
    this->_scroll = std::min(this->_scroll, this->_wrapped.empty() ? std::size_t(0) : this->_wrapped.size() - 1);
    for (int j = 0; j < inner.h && this->_scroll + static_cast<std::size_t>(j) < this->_wrapped.size(); j++)
        painter.text(this->_grid, inner.x, inner.y + j, inner.w, this->_wrapped[this->_scroll + static_cast<std::size_t>(j)]);
    if (this->_wrapped.size() > static_cast<std::size_t>(inner.h) && inner.h > 0) { // where we are, on the last row of the panel
        const std::size_t end = std::min(this->_scroll + static_cast<std::size_t>(inner.h), this->_wrapped.size());
        const std::string percent = this->tr_("reader.more", {{"n", std::to_string(end * 100 / this->_wrapped.size())}});

        painter.text(this->_grid, inner.x + inner.w - xnote::tty::text::cells(percent), rect.y + rect.h - 1, xnote::tty::text::cells(percent), percent, Tone::Info);
    }
}

void xnote::tty::Tty::drawEditor_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect)
{
    const xnote::tty::Rect inner = painter.panel(this->_grid, rect, this->_editId.empty() ? this->tr_("edit.new") : this->tr_("edit.title"));
    const xnote::tty::Tty::Session* session = this->_sessions.count(this->_current) > 0 ? &this->_sessions.at(this->_current) : nullptr;
    const bool encrypted = session != nullptr && (session->info.level & 1) != 0;

    painter.text(this->_grid, inner.x, inner.y, inner.w, this->tr_(encrypted ? "edit.encrypted" : "edit.hint"), Tone::Normal, true);
    this->_editor.draw(this->_grid, {inner.x, inner.y + 2, inner.w, std::max(inner.h - 2, 1)}, painter);
}

void xnote::tty::Tty::drawSettings_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect)
{
    const xnote::tty::Rect inner = painter.panel(this->_grid, rect, this->tr_("settings.title"));
    const std::string values[3] = {
        this->_config.lang == xnote::tty::Lang::Fr ? "Français" : "English",
        xnote::tty::Painter::styleName(this->_config.style),
        this->tr_(this->_config.dark ? "settings.dark" : "settings.light"),
    };
    const char* names[3] = {"settings.language", "settings.style", "settings.theme"};

    for (int i = 0; i < 3; i++) painter.row(this->_grid, inner.x, inner.y + i, inner.w, this->tr_(names[i]), "< " + values[i] + " >", this->_setting == static_cast<std::size_t>(i));
    int y = inner.y + 4;
    if (this->sealedOnShow_()) { // the listing settings of the encrypted base on show (the same as PUT /bases/{b}/settings)
        const xnote::install::BaseEntry entry = this->_services.catalog->find(this->_current);
        const char* extra[3] = {"settings.alias", "settings.display", "settings.failures"};
        const std::string current[3] = {entry.alias, entry.displayName.empty() ? this->tr_("settings.none") : entry.displayName, entry.maxFailures < 0 ? "?" : (entry.maxFailures == 0 ? this->tr_("settings.off") : std::to_string(entry.maxFailures))};

        for (int i = 0; i < 3; i++) painter.row(this->_grid, inner.x, y + i, inner.w, this->tr_(extra[i]), current[i], this->_setting == static_cast<std::size_t>(3 + i));
        y += 4;
    } else if (this->_services.mainRole && this->session_() != nullptr) {
        for (const std::string& line: xnote::tty::text::wrap(this->tr_("settings.locked"), inner.w)) painter.text(this->_grid, inner.x, y++, inner.w, line, Tone::Warn, true);
        y++;
    }
    const std::function<void(const std::string&, const std::string&)> line = [&](const std::string& name, const std::string& value) {
        std::string label = xnote::tty::text::pad(name, 12);

        for (const std::string& part: xnote::tty::text::wrap(value, inner.w - 12)) { // a long web address goes on whole on the next line
            if (y >= inner.y + inner.h) return;
            painter.text(this->_grid, inner.x, y++, inner.w, label + part, Tone::Normal, true);
            label.assign(12, ' ');
        }
    };
    const xnote::tty::Tty::Session* session = this->_sessions.count(this->_current) > 0 ? &this->_sessions.at(this->_current) : nullptr;

    (void)line(this->tr_("settings.base"), session != nullptr ? this->label_() : this->tr_("settings.none"));
    if (session != nullptr) {
        (void)line(this->tr_("settings.mode"), this->tr_("picker.mode." + session->info.mode));
        (void)line(this->tr_("settings.level"), this->tr_("level." + std::to_string(session->info.level)));
        (void)line(this->tr_("settings.access"), this->tr_(session->info.readOnly ? "settings.readonly" : "settings.readwrite"));
    }
    (void)line(this->tr_("settings.server"), this->_services.address.empty() ? this->tr_("settings.noserver") : this->_services.address);
    (void)line(this->tr_("settings.colors"), this->tr_("depth." + std::to_string(static_cast<int>(this->_depth))));
    (void)line(this->tr_("settings.size"), std::to_string(this->_size.cols) + "x" + std::to_string(this->_size.rows));
}

void xnote::tty::Tty::drawHelp_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect)
{
    const xnote::tty::Rect inner = painter.panel(this->_grid, rect, this->tr_("help.title"));
    int y = inner.y;
    const char* parts[] = {"help.keys.global", "help.keys.picker", "help.keys.pages", "help.keys.reader", "help.keys.editor", "help.panic"};

    for (const char* part: parts) {
        for (const std::string& line: xnote::tty::text::wrap(unbroken(this->tr_(part), inner.w), inner.w)) {
            if (y >= inner.y + inner.h) return;
            painter.text(this->_grid, inner.x, y++, inner.w, line, std::string_view(part) == "help.panic" ? Tone::Warn : Tone::Normal);
        }
        y++;
    }
}

void xnote::tty::Tty::present_(const bool full)
{
    const std::vector<std::string> rows = this->_grid.render(this->_depth);
    std::string out;

    if (full || this->_shown.size() != rows.size()) {out += "\x1b[2J"; this->_shown.clear();}
    for (std::size_t y = 0; y < rows.size(); y++) {
        if (y < this->_shown.size() && this->_shown[y] == rows[y]) continue;
        out += "\x1b[" + std::to_string(y + 1) + ";1H" + rows[y];
    }
    this->_shown = rows;
    if (!out.empty()) this->_terminal.write(out);
}
