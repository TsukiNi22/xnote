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
##  @file Panic.cpp

File Description:
##  Tests of the panic key and of the sequence that erases a terminal
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/Panic.hpp"
#include <gtest/gtest.h>
#include <string>

using namespace std::chrono_literals;
using xnote::tty::PanicKeys;

namespace {
const std::chrono::steady_clock::time_point T0 = std::chrono::steady_clock::time_point{} + 1000s;
}

TEST(TtyPanic, ThreePressesWithinTheWindow) {
    PanicKeys keys;

    EXPECT_FALSE(keys.press(T0));
    EXPECT_FALSE(keys.press(T0 + 400ms));
    EXPECT_TRUE(keys.press(T0 + 800ms));
}

TEST(TtyPanic, TheWindowIs1200Milliseconds) {
    EXPECT_EQ(PanicKeys::WINDOW, 1200ms);
    EXPECT_EQ(PanicKeys::PRESSES, 3U);
    PanicKeys keys;

    EXPECT_FALSE(keys.press(T0));
    EXPECT_FALSE(keys.press(T0 + 600ms));
    EXPECT_TRUE(keys.press(T0 + 1199ms));
    PanicKeys slow;

    EXPECT_FALSE(slow.press(T0));
    EXPECT_FALSE(slow.press(T0 + 700ms));
    EXPECT_FALSE(slow.press(T0 + 1400ms)); // the first one is out of the window
    EXPECT_TRUE(slow.press(T0 + 1800ms));
}

TEST(TtyPanic, TheCountRestartsAfterAPanic) {
    PanicKeys keys;

    EXPECT_FALSE(keys.press(T0));
    EXPECT_FALSE(keys.press(T0 + 10ms));
    EXPECT_TRUE(keys.press(T0 + 20ms));
    EXPECT_FALSE(keys.press(T0 + 30ms));
    EXPECT_FALSE(keys.press(T0 + 40ms));
    EXPECT_TRUE(keys.press(T0 + 50ms));
}

TEST(TtyPanic, ResetForgetsThePresses) {
    PanicKeys keys;

    EXPECT_FALSE(keys.press(T0));
    EXPECT_FALSE(keys.press(T0 + 10ms));
    keys.reset();
    EXPECT_FALSE(keys.press(T0 + 20ms));
}

TEST(TtyPanic, TheSequenceErasesTheScreenAndTheScrollback) {
    const std::string_view sequence = xnote::tty::panic_sequence();
    const auto at = [&](const std::string_view part) {return sequence.find(part);};

    ASSERT_NE(at("\x1b[?1049l"), std::string_view::npos); // out of the alternate screen
    ASSERT_NE(at("\x1b[2J"), std::string_view::npos); // the screen
    ASSERT_NE(at("\x1b[3J"), std::string_view::npos); // the scrollback
    EXPECT_NE(at("\x1b[H"), std::string_view::npos);
    EXPECT_NE(at("\x1b[?25h"), std::string_view::npos); // the cursor back
    EXPECT_NE(at("\x1b[?1000l"), std::string_view::npos); // the mouse off
    EXPECT_NE(at("\x1b[?2004l"), std::string_view::npos);
    EXPECT_NE(at("\x1b[0m"), std::string_view::npos);
    EXPECT_LT(at("\x1b[?1049l"), at("\x1b[2J")); // erased after the alternate screen is left, or the old content would stay
    EXPECT_LT(at("\x1b[2J"), at("\x1b[3J"));
    EXPECT_EQ(sequence.substr(sequence.size() - 2), "\x1b" "c"); // the full reset is the last thing
}
