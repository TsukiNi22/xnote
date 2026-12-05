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
##  @file System.cpp

File Description:
##  Tests of the system probes of the guard on this machine (any answer, never a crash)
\**************************************************************/

#include "xnote/guard/System.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <optional>
#include <fstream>
#include <chrono>
#include <string>
#include <thread>
#include <random>

TEST(GuardSystem, SuspendedTimeIsStableWhileAwake) {
    const std::chrono::nanoseconds first = xnote::guard::system::suspended();

    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    const std::chrono::nanoseconds second = xnote::guard::system::suspended();

    EXPECT_GE(first.count(), 0);
    EXPECT_LT(second - first, std::chrono::milliseconds(1000)); // far under the sleep threshold
}

TEST(GuardSystem, ScreenLockAnswersWithoutCrash) {
    const std::optional<bool> first = xnote::guard::system::screenLocked();
    const std::optional<bool> second = xnote::guard::system::screenLocked(); // the bus connection is kept or reopened

    (void)first;
    (void)second;
    SUCCEED();
}

TEST(GuardSystem, DeviceOfAFolderAFileAndNothing) {
    std::random_device seed;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("xnote-device-" + std::to_string(seed()));

    std::filesystem::create_directories(folder);
    std::ofstream(folder / "file.txt") << "fake";
    EXPECT_TRUE(xnote::guard::system::device(folder).has_value());
    EXPECT_EQ(xnote::guard::system::device(folder), xnote::guard::system::device(folder));
    EXPECT_FALSE(xnote::guard::system::device(folder / "file.txt").has_value());
    std::filesystem::remove_all(folder);
    EXPECT_FALSE(xnote::guard::system::device(folder).has_value());
}

TEST(GuardSystem, SourcesAreComplete) {
    const xnote::guard::Sources sources = xnote::guard::system::sources();

    ASSERT_TRUE(sources.now && sources.suspended && sources.screenLocked && sources.device);
    const std::chrono::steady_clock::time_point read = sources.now();
    const std::chrono::steady_clock::time_point clock = std::chrono::steady_clock::now();

    EXPECT_LT(read > clock ? read - clock : clock - read, std::chrono::seconds(1)); // the same clock (wine may step it back by a microsecond between two calls)
}
