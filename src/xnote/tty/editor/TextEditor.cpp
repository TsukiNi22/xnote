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
##  @file TextEditor.cpp

File Description:
##  A small multi-line text editor drawn in the terminal: the way to write a page of an encrypted base without a temporary file
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/editor/TextEditor.hpp"
#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/tty/term/Text.hpp"
#include <algorithm>

using xnote::tty::KeyCode;

void xnote::tty::TextEditor::set(const std::string_view utf8)
{
    this->wipe();
    std::u32string line;

    this->_lines.clear();
    for (const char32_t ch: xnote::tty::text::decode_all(utf8)) {
        if (ch == U'\n') {this->_lines.push_back(line); line.clear();}
        else if (ch != U'\r') line.push_back(ch);
    }
    this->_lines.push_back(line);
    this->_cy = this->_lines.size() - 1;
    this->_cx = this->_lines.back().size();
    this->_top = 0;
    this->_dirty = false;
    this->_discard = false;
}

std::string xnote::tty::TextEditor::text(void) const
{
    std::string out;

    for (std::size_t i = 0; i < this->_lines.size(); i++) {
        if (i > 0) out += '\n';
        out += xnote::tty::text::encode_all(this->_lines[i]);
    }
    return out;
}

void xnote::tty::TextEditor::clamp_(void)
{
    this->_cy = std::min(this->_cy, this->_lines.size() - 1);
    this->_cx = std::min(this->_cx, this->_lines[this->_cy].size());
}

xnote::tty::EditResult xnote::tty::TextEditor::handle(const xnote::tty::Key& key)
{
    std::u32string& line = this->_lines[this->_cy];
    const bool wasDiscard = this->_discard;

    this->_discard = false;
    switch (key.code) {
        case KeyCode::Escape:
            if (this->_dirty && !wasDiscard) {this->_discard = true; return xnote::tty::EditResult::Discard;}
            return xnote::tty::EditResult::Cancel;
        case KeyCode::Char:
            if (key.ctrl) {
                if (key.ch == U's') return xnote::tty::EditResult::Save;
                if (key.ch == U'a') this->_cx = 0;
                else if (key.ch == U'e') this->_cx = line.size();
                else if (key.ch == U'k') {line.erase(this->_cx); this->_dirty = true;}
                break;
            }
            if (key.alt || key.ch < 0x20) break;
            line.insert(this->_cx, 1, key.ch);
            this->_cx++;
            this->_dirty = true;
            break;
        case KeyCode::Tab:
            line.insert(this->_cx, 1, U'\t');
            this->_cx++;
            this->_dirty = true;
            break;
        case KeyCode::Enter: {
            const std::u32string rest = line.substr(this->_cx);

            line.erase(this->_cx);
            this->_lines.insert(this->_lines.begin() + static_cast<std::ptrdiff_t>(this->_cy) + 1, rest);
            this->_cy++;
            this->_cx = 0;
            this->_dirty = true;
            break;
        }
        case KeyCode::Backspace:
            if (this->_cx > 0) {line.erase(this->_cx - 1, 1); this->_cx--; this->_dirty = true;}
            else if (this->_cy > 0) { // join with the line above
                const std::size_t at = this->_lines[this->_cy - 1].size();

                this->_lines[this->_cy - 1] += line;
                this->_lines.erase(this->_lines.begin() + static_cast<std::ptrdiff_t>(this->_cy));
                this->_cy--;
                this->_cx = at;
                this->_dirty = true;
            }
            break;
        case KeyCode::Delete:
            if (this->_cx < line.size()) {line.erase(this->_cx, 1); this->_dirty = true;}
            else if (this->_cy + 1 < this->_lines.size()) {
                line += this->_lines[this->_cy + 1];
                this->_lines.erase(this->_lines.begin() + static_cast<std::ptrdiff_t>(this->_cy) + 1);
                this->_dirty = true;
            }
            break;
        case KeyCode::Left:
            if (this->_cx > 0) this->_cx--;
            else if (this->_cy > 0) {this->_cy--; this->_cx = this->_lines[this->_cy].size();}
            break;
        case KeyCode::Right:
            if (this->_cx < line.size()) this->_cx++;
            else if (this->_cy + 1 < this->_lines.size()) {this->_cy++; this->_cx = 0;}
            break;
        case KeyCode::Up:       if (this->_cy > 0) this->_cy--; break;
        case KeyCode::Down:     if (this->_cy + 1 < this->_lines.size()) this->_cy++; break;
        case KeyCode::PageUp:   this->_cy = this->_cy > 10 ? this->_cy - 10 : 0; break;
        case KeyCode::PageDown: this->_cy = std::min(this->_cy + 10, this->_lines.size() - 1); break;
        case KeyCode::Home:     this->_cx = 0; break;
        case KeyCode::End:      this->_cx = line.size(); break;
        default: break;
    }
    this->clamp_();
    return xnote::tty::EditResult::Editing;
}

void xnote::tty::TextEditor::draw(xnote::tty::Grid& grid, const xnote::tty::Rect& rect, const xnote::tty::Painter& painter)
{
    const std::size_t height = static_cast<std::size_t>(std::max(rect.h, 1));

    if (this->_cy < this->_top) this->_top = this->_cy;
    if (this->_cy >= this->_top + height) this->_top = this->_cy - height + 1;
    // Long lines scroll sideways by the caret column
    const int width = std::max(rect.w, 1);

    for (std::size_t j = 0; j < height && this->_top + j < this->_lines.size(); j++) {
        const std::u32string& line = this->_lines[this->_top + j];
        const bool current = this->_top + j == this->_cy;
        std::size_t from = 0;

        if (current) { // the caret column must fit
            int cells = 0;

            for (std::size_t i = 0; i < this->_cx; i++) cells += xnote::tty::text::width(line[i]);
            while (cells >= width && from < this->_cx) {cells -= xnote::tty::text::width(line[from]); from++;}
        }
        painter.text(grid, rect.x, rect.y + static_cast<int>(j), width, xnote::tty::text::encode_all(std::u32string_view(line).substr(from)));
        if (current) {
            int cells = 0;

            for (std::size_t i = from; i < this->_cx; i++) cells += xnote::tty::text::width(line[i]);
            painter.cursor(grid, rect.x + cells, rect.y + static_cast<int>(j));
        }
    }
}

void xnote::tty::TextEditor::wipe(void)
{
    for (std::u32string& line: this->_lines) {
        if (!line.empty()) xnote::crypto::memory::wipe(line.data(), line.size() * sizeof(char32_t));
        line.clear();
    }
    this->_lines.assign(1, U"");
    this->_cx = 0;
    this->_cy = 0;
    this->_top = 0;
    this->_dirty = false;
    this->_discard = false;
}

xnote::tty::TextEditor::~TextEditor()
{
    this->wipe();
}
