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
##  @file KeyParser.cpp

File Description:
##  Keys from the bytes of a terminal: UTF-8 characters, escape sequences (arrows, F1, mouse), Ctrl keys
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/tty/term/KeyParser.hpp"
#include "xnote/tty/term/Text.hpp"
#include <string_view>
#include <cstdlib>
#include <string>

using xnote::tty::Key;
using xnote::tty::KeyCode;

static constexpr std::uint8_t ESC = 0x1B;

// "1;5A": numbers separated by ';'
static std::vector<int> numbers(const std::string_view params)
{
    std::vector<int> out;
    int value = -1;

    for (const char c: params) {
        if (c >= '0' && c <= '9') value = (value < 0 ? 0 : value) * 10 + (c - '0');
        else {out.push_back(value); value = -1;}
    }
    out.push_back(value);
    return out;
}

// ESC O final
static void ss3_key(const std::uint8_t final, Key& key, bool& known)
{
    switch (final) {
        case 'A': key.code = KeyCode::Up; break;
        case 'B': key.code = KeyCode::Down; break;
        case 'C': key.code = KeyCode::Right; break;
        case 'D': key.code = KeyCode::Left; break;
        case 'H': key.code = KeyCode::Home; break;
        case 'F': key.code = KeyCode::End; break;
        case 'P': key.code = KeyCode::Help; break;
        default: known = false; break;
    }
}

// SGR mouse after "<": button;x;y, M press, m release
static void mouse_key(const std::string_view params, const char final, Key& key, bool& known)
{
    const std::vector<int> n = numbers(params);

    if (n.size() == 3 && final == 'M') {
        key.code = KeyCode::Mouse;
        key.button = n[0] & ~(4 | 8 | 16 | 32); // the modifier and motion bits out
        key.x = n[1];
        key.y = n[2];
        if ((n[0] & 32) != 0) known = false; // a drag: not used
    } else known = false;
}

// ESC [ params final: the key of the final byte, or of the number before '~'
static void csi_key(const char final, const std::vector<int>& n, Key& key, bool& known)
{
    switch (final) {
        case 'A': key.code = KeyCode::Up; break;
        case 'B': key.code = KeyCode::Down; break;
        case 'C': key.code = KeyCode::Right; break;
        case 'D': key.code = KeyCode::Left; break;
        case 'H': key.code = KeyCode::Home; break;
        case 'F': key.code = KeyCode::End; break;
        case 'Z': key.code = KeyCode::BackTab; break;
        case 'P': key.code = KeyCode::Help; break;
        case '~':
            switch (n.empty() ? -1 : n[0]) {
                case 1: case 7: key.code = KeyCode::Home; break;
                case 4: case 8: key.code = KeyCode::End; break;
                case 3: key.code = KeyCode::Delete; break;
                case 5: key.code = KeyCode::PageUp; break;
                case 6: key.code = KeyCode::PageDown; break;
                case 11: key.code = KeyCode::Help; break;
                default: known = false; break;
            }
            break;
        default: known = false; break;
    }
}

// ESC [ params final  and  ESC O final; returns the bytes used, 0 = unfinished, -1 = not a sequence
static std::size_t sequence(const std::span<const std::uint8_t> bytes, Key& key, bool& known)
{
    known = true;
    if (bytes.size() < 2) return 0;
    if (bytes[1] == 'O') { // SS3: F1 and the application mode arrows
        if (bytes.size() < 3) return 0;
        ss3_key(bytes[2], key, known);
        return 3;
    }
    // CSI: parameters 0x30..0x3F, intermediates 0x20..0x2F, final 0x40..0x7E
    std::size_t i = 2;

    while (i < bytes.size() && bytes[i] >= 0x20 && bytes[i] <= 0x3F) i++;
    if (i >= bytes.size()) return 0;
    const std::string params(reinterpret_cast<const char*>(bytes.data()) + 2, i - 2);
    const char final = static_cast<char>(bytes[i]);
    const std::size_t used = i + 1;

    if (!params.empty() && params[0] == '<' && (final == 'M' || final == 'm')) { // SGR mouse: <button;x;y, M press, m release
        mouse_key(std::string_view(params).substr(1), final, key, known);
        return used;
    }
    const std::vector<int> n = numbers(params);
    const int modifier = n.size() >= 2 && n[1] > 1 ? n[1] - 1 : 0;

    key.ctrl = (modifier & 4) != 0;
    key.alt = (modifier & 2) != 0;
    csi_key(final, n, key, known);
    return used;
}

std::size_t xnote::tty::KeyParser::parse_(const std::span<const std::uint8_t> bytes, xnote::tty::Key& key, bool& complete) const
{
    const std::uint8_t first = bytes[0];

    key = Key{};
    complete = true;
    if (first == ESC) {
        if (bytes.size() == 1) {complete = false; return 0;} // a lone ESC: wait for flush
        if (bytes[1] == '[' || bytes[1] == 'O') {
            bool known = true;
            const std::size_t used = sequence(bytes, key, known);

            if (used == 0) {complete = false; return 0;}
            if (!known) key = Key{};
            return used;
        }
        if (bytes[1] == ESC) {key.code = KeyCode::Escape; return 1;} // two presses in one read: the first is a key by itself
        // ESC then a key: that key with alt
        std::size_t used = 1;
        bool sub = false;
        const std::size_t n = this->parse_(bytes.subspan(1), key, sub);

        if (!sub) {complete = false; return 0;}
        used += n;
        key.alt = true;
        return used;
    }
    if (first == 0x03) {key.code = KeyCode::Interrupt; return 1;}
    if (first == '\r' || first == '\n') {key.code = KeyCode::Enter; return 1;}
    if (first == '\t') {key.code = KeyCode::Tab; return 1;}
    if (first == 0x7F || first == 0x08) {key.code = KeyCode::Backspace; return 1;}
    if (first < 0x20) { // Ctrl+A is 0x01
        key.code = KeyCode::Char;
        key.ch = static_cast<char32_t>(first + 0x60);
        key.ctrl = true;
        return 1;
    }
    // UTF-8: the whole sequence must be here
    std::size_t need = 1;

    if (first >= 0xF0) need = 4;
    else if (first >= 0xE0) need = 3;
    else if (first >= 0xC0) need = 2;
    if (bytes.size() < need) {complete = false; return 0;}
    std::size_t pos = 0;
    const std::string_view view(reinterpret_cast<const char*>(bytes.data()), need);

    key.code = KeyCode::Char;
    key.ch = xnote::tty::text::decode(view, pos);
    return pos;
}

std::vector<xnote::tty::Key> xnote::tty::KeyParser::feed(const std::span<const std::uint8_t> bytes)
{
    std::vector<Key> keys;
    std::array<std::uint8_t, KeyParser::LIMIT * 4> work{};
    std::size_t size = 0;
    std::size_t taken = 0;

    // The pending bytes first, then the new ones, one work buffer at a time: every byte of a long paste is read
    for (std::size_t i = 0; i < this->_size; i++) work[size++] = this->_pending[i];
    this->_size = 0;
    do {
        while (taken < bytes.size() && size < work.size()) work[size++] = bytes[taken++];
        std::size_t pos = 0;

        while (pos < size) {
            Key key;
            bool complete = true;
            const std::size_t used = this->parse_(std::span<const std::uint8_t>(work.data() + pos, size - pos), key, complete);

            if (!complete) break; // the rest waits for the next bytes
            pos += used == 0 ? 1 : used;
            if (key.code != KeyCode::None) keys.push_back(key);
        }
        for (std::size_t i = pos; i < size; i++) work[i - pos] = work[i];
        size -= pos;
        if (size > KeyParser::LIMIT) size = 0; // too long to be a key
    } while (taken < bytes.size());
    xnote::crypto::memory::wipe(this->_pending.data(), this->_pending.size());
    for (std::size_t i = 0; i < size; i++) this->_pending[i] = work[i];
    this->_size = size;
    xnote::crypto::memory::wipe(work.data(), work.size());
    return keys;
}

std::vector<xnote::tty::Key> xnote::tty::KeyParser::flush(void)
{
    std::vector<Key> keys;

    if (this->_size >= 1 && this->_pending[0] == ESC) {
        Key key;

        key.code = KeyCode::Escape;
        keys.push_back(key);
    }
    xnote::crypto::memory::wipe(this->_pending.data(), this->_pending.size());
    this->_size = 0;
    return keys;
}

xnote::tty::KeyParser::~KeyParser()
{
    xnote::crypto::memory::wipe(this->_pending.data(), this->_pending.size());
}
