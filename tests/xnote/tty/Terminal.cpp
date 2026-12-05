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
##  @file Terminal.cpp

File Description:
##  Tests of the color depth of a terminal, from its environment
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/ITerminal.hpp"
#include <gtest/gtest.h>
#include <string>
#include <map>

using xnote::tty::Depth;

namespace {

Depth depthOf(const std::map<std::string, std::string>& env, const bool windows = false)
{
    return xnote::tty::detect_depth([&env](const char* name) -> const char* {
        const auto it = env.find(name);

        return it == env.end() ? nullptr : it->second.c_str();
    }, windows);
}

} // namespace

TEST(TtyTerminal, NoColorWins) {
    EXPECT_EQ(depthOf({{"NO_COLOR", "1"}, {"COLORTERM", "truecolor"}, {"TERM", "xterm-256color"}}), Depth::None);
    EXPECT_EQ(depthOf({{"NO_COLOR", "1"}}, true), Depth::None);
    EXPECT_EQ(depthOf({{"NO_COLOR", ""}, {"TERM", "xterm"}}), Depth::Ansi16); // empty: not set
}

TEST(TtyTerminal, TrueColorFromColorterm) {
    EXPECT_EQ(depthOf({{"COLORTERM", "truecolor"}, {"TERM", "xterm"}}), Depth::TrueColor);
    EXPECT_EQ(depthOf({{"COLORTERM", "24bit"}, {"TERM", "xterm"}}), Depth::TrueColor);
}

TEST(TtyTerminal, TheTermNameGivesTheRest) {
    EXPECT_EQ(depthOf({{"TERM", "xterm-256color"}}), Depth::Ansi256);
    EXPECT_EQ(depthOf({{"TERM", "screen"}}), Depth::Ansi16);
    EXPECT_EQ(depthOf({{"TERM", "linux"}}), Depth::Ansi16);
    EXPECT_EQ(depthOf({{"TERM", "dumb"}}), Depth::None);
    EXPECT_EQ(depthOf({}), Depth::None);
}

TEST(TtyTerminal, WindowsConsoleIsTrueColor) {
    EXPECT_EQ(depthOf({}, true), Depth::TrueColor);
}
