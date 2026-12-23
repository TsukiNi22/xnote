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
##  @file Grid.cpp

File Description:
##  Tests of the grid of cells and its ANSI rendering
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/term/Grid.hpp"
#include <gtest/gtest.h>

using xnote::tty::Attr;
using xnote::tty::Depth;
using xnote::tty::Grid;

TEST(TtyGrid, StartsBlank) {
    Grid grid(5, 2);

    EXPECT_EQ(grid.cols(), 5);
    EXPECT_EQ(grid.rows(), 2);
    EXPECT_EQ(grid.at(0, 0).ch, U' ');
    EXPECT_EQ(grid.plain(), "\n");
}

TEST(TtyGrid, TextIsClippedToTheGridAndToMaxCells) {
    Grid grid(6, 1);

    EXPECT_EQ(grid.text(2, 0, "abcdefgh", {}), 6);
    EXPECT_EQ(grid.line(0), "  abcd");
    EXPECT_EQ(grid.text(0, 0, "xyz", {}, 2), 2);
    EXPECT_EQ(grid.line(0), "xyabcd");
    grid.put(-1, 0, U'!', {}); // outside: ignored
    grid.put(0, 5, U'!', {});
    EXPECT_EQ(grid.line(0), "xyabcd");
}

TEST(TtyGrid, WideCharactersTakeTwoCells) {
    Grid grid(4, 1);

    grid.text(0, 0, "\xE4\xB8\xAD" "a", {});
    EXPECT_EQ(grid.at(0, 0).ch, U'中');
    EXPECT_EQ(grid.at(1, 0).ch, U'\0');
    EXPECT_EQ(grid.at(2, 0).ch, U'a');
    EXPECT_EQ(grid.line(0), "\xE4\xB8\xAD" "a");
    grid.put(3, 0, U'中', {}); // no room for the second half: a space
    EXPECT_EQ(grid.at(3, 0).ch, U' ');
}

TEST(TtyGrid, FillAndHline) {
    Grid grid(4, 2);

    grid.fill(1, 0, 2, 2, {}, U'#');
    grid.hline(0, 1, 4, U'-', {});
    EXPECT_EQ(grid.line(0), " ##");
    EXPECT_EQ(grid.line(1), "----");
}

TEST(TtyGrid, SgrAtEachDepth) {
    Attr attr;

    attr.fg = 0x3ddc97;
    attr.bg = 0x0b0d0f;
    attr.flags = xnote::tty::ATTR_BOLD | xnote::tty::ATTR_REVERSE;
    EXPECT_EQ(xnote::tty::sgr(attr, Depth::TrueColor), "0;1;7;38;2;61;220;151;48;2;11;13;15");
    EXPECT_EQ(xnote::tty::sgr(attr, Depth::None), "0;1;7");
    EXPECT_EQ(xnote::tty::sgr({}, Depth::TrueColor), "0"); // the colors of the terminal
    const std::string c256 = xnote::tty::sgr(attr, Depth::Ansi256);

    EXPECT_NE(c256.find(";38;5;"), std::string::npos);
    EXPECT_NE(c256.find(";48;5;"), std::string::npos);
    const std::string c16 = xnote::tty::sgr(attr, Depth::Ansi16);

    EXPECT_EQ(c16.find("38;"), std::string::npos); // only the 30..37 / 90..97 codes
    EXPECT_EQ(c16.find("5;"), std::string::npos);
    EXPECT_TRUE(c16.find(";3") != std::string::npos || c16.find(";9") != std::string::npos); // a 30..37 or 90..97 foreground
}

TEST(TtyGrid, TheGrayRampAndTheCube) {
    Attr gray;

    gray.fg = 0x808080;
    EXPECT_EQ(xnote::tty::sgr(gray, Depth::Ansi256), "0;38;5;243");
    gray.fg = 0x000000;
    EXPECT_EQ(xnote::tty::sgr(gray, Depth::Ansi256), "0;38;5;16");
    gray.fg = 0xFFFFFF;
    EXPECT_EQ(xnote::tty::sgr(gray, Depth::Ansi256), "0;38;5;231");
    gray.fg = 0xFF0000;
    EXPECT_EQ(xnote::tty::sgr(gray, Depth::Ansi256), "0;38;5;196");
}

TEST(TtyGrid, RenderChangesTheAttributeOnlyWhenItChanges) {
    Grid grid(4, 1);
    Attr red;

    red.fg = 0xFF0000;
    grid.text(0, 0, "ab", red);
    grid.text(2, 0, "cd", {});
    const std::vector<std::string> rows = grid.render(Depth::TrueColor);

    ASSERT_EQ(rows.size(), 1U);
    EXPECT_EQ(rows[0], "\x1b[0;38;2;255;0;0mab\x1b[0mcd\x1b[0m");
    EXPECT_EQ(grid.render(Depth::None)[0], "\x1b[0mabcd\x1b[0m");
}

TEST(TtyGrid, RenderSkipsTheSecondHalfOfAWideCharacter) {
    Grid grid(3, 1);

    grid.text(0, 0, "\xE4\xB8\xAD", {});
    EXPECT_EQ(grid.render(Depth::None)[0], "\x1b[0m\xE4\xB8\xAD \x1b[0m");
}

TEST(TtyGrid, ResizeBlanksEverything) {
    Grid grid(3, 1);

    grid.text(0, 0, "abc", {});
    grid.resize(2, 2);
    EXPECT_EQ(grid.plain(), "\n");
    grid.resize(-4, 3); // never negative
    EXPECT_EQ(grid.cols(), 0);
}
