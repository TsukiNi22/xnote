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
##  @file TtyType.hpp

File Description:
##  Types of the terminal UI: styles, colors, cells, keys, palette
\**************************************************************/

#ifndef TTYTYPE_H
    #define TTYTYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <cstdint> // std::uint8_t, std::uint32_t
    #include <cstddef> // std::size_t

namespace xnote::tty { // namespace start
//----------------------------------------------------------------//
/* ENUM */

// The 5 TTY styles of the design (web/styles/tty-styles.js)
enum class Style: std::uint8_t {
    Rounded, // boxes with rounded corners, the label in the border
    Rails, // left rails and filled rows
    Powerline, // segments with arrows (needs a powerline font)
    Plain, // plain text, markdown like
    Phosphor, // green CRT with double lines
};

enum class Depth: std::uint8_t {
    None, // NO_COLOR or a dumb terminal: bold, underline and reverse only
    Ansi16,
    Ansi256,
    TrueColor,
};

enum class Lang: std::uint8_t {
    En,
    Fr,
};

enum class KeyCode: std::uint8_t {
    None,
    Char, // a printable character (Key::ch), maybe with ctrl or alt
    Enter,
    Escape,
    Tab,
    BackTab,
    Backspace,
    Delete,
    Up,
    Down,
    Left,
    Right,
    Home,
    End,
    PageUp,
    PageDown,
    Help, // F1
    Interrupt, // Ctrl+C (raw mode: no signal)
    Mouse, // Key::button, x, y (1 based cells)
    Resize,
};

// Intent of a block: the color and the icon of a message
enum class Tone: std::uint8_t {
    Normal,
    Info,
    Ok,
    Warn,
    Danger,
};

//----------------------------------------------------------------//
/* STRUCT */

constexpr std::uint32_t COLOR_DEFAULT = 0xFFFFFFFFU; // the color of the terminal
constexpr std::uint8_t ATTR_BOLD = 1;
constexpr std::uint8_t ATTR_ITALIC = 2;
constexpr std::uint8_t ATTR_DIM = 4;
constexpr std::uint8_t ATTR_UNDER = 8;
constexpr std::uint8_t ATTR_REVERSE = 16;

constexpr int MOUSE_LEFT = 0;
constexpr int MOUSE_WHEEL_UP = 64;
constexpr int MOUSE_WHEEL_DOWN = 65;

struct Attr {
    std::uint32_t fg = xnote::tty::COLOR_DEFAULT; // 0xRRGGBB
    std::uint32_t bg = xnote::tty::COLOR_DEFAULT;
    std::uint8_t flags = 0;

    bool operator==(const Attr& other) const = default;
};

struct Cell {
    char32_t ch = U' '; // 0: the second half of a wide character
    xnote::tty::Attr attr;

    bool operator==(const Cell& other) const = default;
};

struct Key {
    xnote::tty::KeyCode code = xnote::tty::KeyCode::None;
    char32_t ch = 0;
    bool ctrl = false;
    bool alt = false;
    int button = 0; // Mouse: MOUSE_LEFT, MOUSE_WHEEL_UP, MOUSE_WHEEL_DOWN, others
    int x = 0;
    int y = 0;
};

struct Size {
    int cols = 80;
    int rows = 24;

    bool operator==(const Size& other) const = default;
};

struct Palette {
    std::uint32_t bg, fg, muted, dim, border, surface, alt, head;
    std::uint32_t accent, accentSoft, accentText, warn, danger, ok, info;
};

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

} // namespace end
#endif /* TTYTYPE_H */
