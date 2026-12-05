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
##  @file Triggers.cpp

File Description:
##  Tests of the small triggers: watchdog (heartbeat, idle), sleep jump, screen lock
\**************************************************************/

#include "xnote/guard/ScreenLock.hpp"
#include "xnote/guard/SleepJump.hpp"
#include "xnote/guard/Watchdog.hpp"
#include <gtest/gtest.h>
#include <optional>
#include <chrono>

using namespace std::chrono_literals;

namespace {

const std::chrono::steady_clock::time_point T0 = std::chrono::steady_clock::time_point(1000s);

} // namespace

/* ------------------------------- watchdog ------------------------------- */

TEST(Watchdog, DisarmedByDefaultNeverExpires) {
    xnote::guard::Watchdog dog(20s);

    EXPECT_FALSE(dog.armed());
    EXPECT_EQ(dog.limit(), 20s);
    EXPECT_FALSE(dog.expired(T0 + 1h));
}

TEST(Watchdog, ExpiresAtTheLimitAfterTheArm) {
    xnote::guard::Watchdog dog(20s);

    dog.arm(T0);
    EXPECT_FALSE(dog.expired(T0 + 19999ms));
    EXPECT_TRUE(dog.expired(T0 + 20s));
}

TEST(Watchdog, AFeedMovesTheDeadline) {
    xnote::guard::Watchdog dog(20s);

    dog.arm(T0);
    dog.feed(T0 + 15s);
    EXPECT_FALSE(dog.expired(T0 + 30s));
    EXPECT_TRUE(dog.expired(T0 + 35s));
}

TEST(Watchdog, ALateFeedNeverMovesTheDeadlineBack) {
    xnote::guard::Watchdog dog(20s);

    dog.arm(T0 + 10s);
    dog.feed(T0); // an older time point (a request that waited)
    EXPECT_FALSE(dog.expired(T0 + 25s));
}

TEST(Watchdog, DisarmStopsAndZeroLimitNeverExpires) {
    xnote::guard::Watchdog dog(20s);
    xnote::guard::Watchdog off(0s);

    dog.arm(T0);
    dog.disarm();
    EXPECT_FALSE(dog.expired(T0 + 1h));
    off.arm(T0);
    EXPECT_FALSE(off.expired(T0 + 24h));
}

/* ------------------------------- sleep jump ------------------------------- */

TEST(SleepJump, FirstCheckIsTheBaseLine) {
    xnote::guard::SleepJump sleep(5000ms);

    EXPECT_FALSE(sleep.check(1h)); // the machine slept before the arm: not a sleep of this session
}

TEST(SleepJump, SmallDriftIsNotASleep) {
    xnote::guard::SleepJump sleep(5000ms);

    EXPECT_FALSE(sleep.check(10s));
    EXPECT_FALSE(sleep.check(10s + 4999ms));
    EXPECT_FALSE(sleep.check(10s + 9998ms)); // the base line moved at each check
}

TEST(SleepJump, AJumpOverTheThresholdIsASleepOnce) {
    xnote::guard::SleepJump sleep(5000ms);

    EXPECT_FALSE(sleep.check(10s));
    EXPECT_TRUE(sleep.check(10s + 2min));
    EXPECT_FALSE(sleep.check(10s + 2min));
}

TEST(SleepJump, ResetStartsAgain) {
    xnote::guard::SleepJump sleep(5000ms);

    EXPECT_FALSE(sleep.check(10s));
    sleep.reset();
    EXPECT_FALSE(sleep.check(1h));
}

/* ------------------------------- screen lock ------------------------------- */

TEST(ScreenLock, FiresOnTheEdgeOnly) {
    xnote::guard::ScreenLock screen;

    EXPECT_FALSE(screen.check(false));
    EXPECT_TRUE(screen.check(true));
    EXPECT_FALSE(screen.check(true)); // still locked: once
    EXPECT_FALSE(screen.check(false));
    EXPECT_TRUE(screen.check(true));
}

TEST(ScreenLock, LockedAtTheStartIsTheBaseLine) {
    xnote::guard::ScreenLock screen;

    EXPECT_FALSE(screen.check(true)); // a stuck hint never wipes in a loop
    EXPECT_FALSE(screen.check(true));
}

TEST(ScreenLock, UnknownKeepsTheLastState) {
    xnote::guard::ScreenLock screen;

    EXPECT_FALSE(screen.check(std::nullopt));
    EXPECT_FALSE(screen.check(false));
    EXPECT_FALSE(screen.check(std::nullopt));
    EXPECT_TRUE(screen.check(true));
}

TEST(ScreenLock, ResetForgetsTheState) {
    xnote::guard::ScreenLock screen;

    EXPECT_FALSE(screen.check(false));
    screen.reset();
    EXPECT_FALSE(screen.check(true));
}
