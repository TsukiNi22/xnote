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
##  @file Painter.cpp

File Description:
##  Tests of the 5 TTY styles: each one drawn to a grid and read back as text
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/term/Painter.hpp"
#include "xnote/tty/term/Text.hpp"
#include <gtest/gtest.h>
#include <string>

using xnote::tty::Grid;
using xnote::tty::Painter;
using xnote::tty::Style;
using xnote::tty::Tone;

namespace {

const Style ALL[] = {Style::Rounded, Style::Rails, Style::Powerline, Style::Plain, Style::Phosphor};

std::string drawn(const Style style, const bool selected = true)
{
    Grid grid(60, 14);
    const Painter painter(style, true, false);

    painter.background(grid);
    const int used = painter.title(grid, 0, "xnote --tty", "Bases");
    const xnote::tty::Rect inner = painter.panel(grid, {1, used, 58, 8}, "Pages");

    painter.row(grid, inner.x, inner.y, inner.w, "Alpha", "Notes", selected);
    painter.row(grid, inner.x, inner.y + 1, inner.w, "Beta", "LOCKED", false, Tone::Warn);
    painter.message(grid, 1, 12, 58, "Saved.", Tone::Ok);
    painter.keys(grid, 13, {{"Enter", "open"}, {"q", "quit"}});
    return grid.plain();
}

} // namespace

TEST(TtyPainter, EveryStyleDrawsTheSameContent) {
    for (const Style style: ALL) {
        const std::string text = drawn(style);

        EXPECT_NE(text.find("xnote --tty"), std::string::npos) << Painter::styleName(style);
        EXPECT_NE(text.find("Pages"), std::string::npos) << Painter::styleName(style);
        EXPECT_NE(text.find("Alpha"), std::string::npos) << Painter::styleName(style);
        EXPECT_NE(text.find("Notes"), std::string::npos) << Painter::styleName(style);
        EXPECT_NE(text.find("Beta"), std::string::npos) << Painter::styleName(style);
        EXPECT_NE(text.find("✓ Saved."), std::string::npos) << Painter::styleName(style);
        EXPECT_NE(text.find("open"), std::string::npos) << Painter::styleName(style);
    }
}

TEST(TtyPainter, TheHelpKeyStaysOnANarrowTerminal) {
    const std::vector<xnote::tty::Hint> hints = {{"Enter", "open"}, {"n", "new page"}, {"/", "filter"}, {"?", "help"}, {"q", "quit"}};

    for (const Style style: ALL) {
        Grid grid(30, 1);

        Painter(style, true, false).keys(grid, 0, hints);
        const std::string text = grid.plain();

        EXPECT_NE(text.find("open"), std::string::npos) << Painter::styleName(style);
        EXPECT_NE(text.find("help"), std::string::npos) << Painter::styleName(style);
        EXPECT_EQ(text.find("quit"), std::string::npos) << Painter::styleName(style);
    }
}

TEST(TtyPainter, ARowKeepsABlankBetweenItsTwoColumns) {
    Grid grid(20, 1);

    Painter(Style::Rounded, true, false).row(grid, 0, 0, 20, "A very long name of base", "LOCKED", false, Tone::Normal);
    EXPECT_NE(grid.plain().find(" LOCKED"), std::string::npos);
}

TEST(TtyPainter, EachStyleHasItsOwnLook) {
    EXPECT_NE(drawn(Style::Rounded).find("╭"), std::string::npos); // ╭
    EXPECT_EQ(drawn(Style::Rounded).find("╔"), std::string::npos);
    EXPECT_NE(drawn(Style::Phosphor).find("╔"), std::string::npos); // ╔ double lines
    EXPECT_NE(drawn(Style::Rails).find("██"), std::string::npos); // the rail
    EXPECT_NE(drawn(Style::Rails).find("▌"), std::string::npos);
    EXPECT_NE(drawn(Style::Powerline).find(""), std::string::npos); // the arrow
    EXPECT_NE(drawn(Style::Plain).find("# xnote --tty"), std::string::npos);
    EXPECT_NE(drawn(Style::Plain).find("## Pages"), std::string::npos);
    EXPECT_NE(drawn(Style::Plain).find("> Alpha"), std::string::npos);
    EXPECT_NE(drawn(Style::Plain).find("[Enter]"), std::string::npos);
}

TEST(TtyPainter, TheSelectionIsMarkedInEveryStyle) {
    for (const Style style: ALL) {
        const std::string on = drawn(style, true);
        const std::string off = drawn(style, false);

        EXPECT_NE(on, off) << Painter::styleName(style);
    }
}

TEST(TtyPainter, MonoDropsTheColorsAndReversesTheSelection) {
    Grid grid(30, 3);
    const Painter painter(Style::Rounded, true, true);

    painter.background(grid);
    painter.row(grid, 0, 0, 30, "Alpha", "x", true);
    EXPECT_EQ(grid.at(5, 0).attr.fg, xnote::tty::COLOR_DEFAULT);
    EXPECT_EQ(grid.at(5, 0).attr.bg, xnote::tty::COLOR_DEFAULT);
    const Painter colored(Style::Rounded, true, false);

    colored.row(grid, 0, 1, 30, "Alpha", "x", true);
    EXPECT_NE(grid.at(5, 1).attr.bg, xnote::tty::COLOR_DEFAULT);
    const Painter plain(Style::Plain, true, false);

    plain.row(grid, 0, 2, 30, "Alpha", "x", true);
    EXPECT_NE(grid.at(5, 2).attr.flags & xnote::tty::ATTR_REVERSE, 0);
}

TEST(TtyPainter, PhosphorIsAlwaysDark) {
    EXPECT_EQ(Painter::palette(Style::Phosphor, false).bg, Painter::palette(Style::Phosphor, true).bg);
    EXPECT_NE(Painter::palette(Style::Rounded, false).bg, Painter::palette(Style::Rounded, true).bg);
}

TEST(TtyPainter, StyleNamesParse) {
    for (const Style style: ALL) {
        Style parsed = Style::Plain;

        ASSERT_TRUE(Painter::parseStyle(Painter::styleName(style), parsed));
        EXPECT_EQ(parsed, style);
    }
    Style unchanged = Style::Rails;

    EXPECT_FALSE(Painter::parseStyle("fancy", unchanged));
    EXPECT_EQ(unchanged, Style::Rails);
}

TEST(TtyPainter, LongTextsAreCutAndNeverLeaveTheRow) {
    Grid grid(20, 3);
    const Painter painter(Style::Rounded, true, false);

    painter.row(grid, 0, 0, 20, std::string(60, 'x'), "RIGHT", false);
    EXPECT_NE(grid.line(0).find("…"), std::string::npos);
    EXPECT_NE(grid.line(0).find("RIGHT"), std::string::npos);
    EXPECT_LE(xnote::tty::text::cells(grid.line(0)), 20);
    const xnote::tty::Rect tiny = painter.panel(grid, {0, 0, 3, 2}, "Label"); // too small: no frame, no crash

    EXPECT_EQ(tiny.w, 3);
}

TEST(TtyPainter, CursorReversesACell) {
    Grid grid(5, 1);
    const Painter painter(Style::Rounded, true, false);

    painter.cursor(grid, 2, 0);
    EXPECT_NE(grid.at(2, 0).attr.flags & xnote::tty::ATTR_REVERSE, 0);
    EXPECT_EQ(grid.at(1, 0).attr.flags & xnote::tty::ATTR_REVERSE, 0);
}
