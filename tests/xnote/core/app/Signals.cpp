/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file Signals.cpp

File Description:
##  Unit tests of the stop signals (Ctrl+C, termination): the flag read by the run loop
\**************************************************************/

#include "xnote/core/app/Signals.hpp"
#include <gtest/gtest.h>
#include <csignal>

/* ------------------------------- Signals ------------------------------- */

TEST(Signals, FlagIsClearAtFirst) {
    xnote::core::clear_stop_signal();
    EXPECT_FALSE(xnote::core::stop_signalled());
}

TEST(Signals, TermSetsTheFlag) {
    xnote::core::clear_stop_signal();
    xnote::core::install_stop_signals();
    std::raise(SIGTERM);
    EXPECT_TRUE(xnote::core::stop_signalled());
    xnote::core::restore_stop_signals();
    xnote::core::clear_stop_signal();
}

TEST(Signals, InterruptSetsTheFlag) {
    xnote::core::clear_stop_signal();
    xnote::core::install_stop_signals();
    std::raise(SIGINT);
    EXPECT_TRUE(xnote::core::stop_signalled());
    xnote::core::restore_stop_signals();
    xnote::core::clear_stop_signal();
}

TEST(Signals, ClearResetsTheFlag) {
    xnote::core::install_stop_signals();
    std::raise(SIGTERM);
    xnote::core::clear_stop_signal();
    EXPECT_FALSE(xnote::core::stop_signalled());
    xnote::core::restore_stop_signals();
}

TEST(Signals, InstallTwiceIsHarmless) {
    xnote::core::clear_stop_signal();
    xnote::core::install_stop_signals();
    xnote::core::install_stop_signals();
    std::raise(SIGTERM);
    EXPECT_TRUE(xnote::core::stop_signalled());
    xnote::core::restore_stop_signals();
    xnote::core::restore_stop_signals();
    xnote::core::clear_stop_signal();
}
