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
##  @file Guard.cpp

File Description:
##  Tests of the guard with a fake clock and fake probes: every trigger, the arming, the close delay, the thread
\**************************************************************/

#include "xnote/server/ServerType.hpp"
#include "xnote/guard/GuardType.hpp"
#include "xnote/server/Router.hpp"
#include "xnote/guard/Guard.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <optional>
#include <cstdint>
#include <chrono>
#include <string>
#include <thread>
#include <vector>
#include <mutex>
#include <map>

using namespace std::chrono_literals;
using xnote::guard::Reason;

/* ------------------------------- fixture ------------------------------- */

namespace {

// the outside world of the guard, moved by the tests (and read by the thread of one test)
struct World {
    mutable std::mutex lock;
    std::chrono::steady_clock::time_point now = std::chrono::steady_clock::time_point(1000s);
    std::chrono::nanoseconds suspended = 3s;
    std::optional<bool> screen = false;
    std::map<std::string, std::uint64_t> devices = {{"/media/key/b-1", 7}, {"/home/user.example/b-2", 1}};

    void advance(const std::chrono::milliseconds step)
    {
        std::lock_guard guard(this->lock);

        this->now += step;
    };

    xnote::guard::Sources sources(void)
    {
        xnote::guard::Sources out;

        out.now = [this]() {std::lock_guard guard(this->lock); return this->now;};
        out.suspended = [this]() {std::lock_guard guard(this->lock); return this->suspended;};
        out.screenLocked = [this]() {std::lock_guard guard(this->lock); return this->screen;};
        out.device = [this](const std::filesystem::path& folder) -> std::optional<std::uint64_t> {
            std::lock_guard guard(this->lock);
            const auto it = this->devices.find(folder.generic_string());

            if (it == this->devices.end()) return std::nullopt;
            return it->second;
        };
        return out;
    };
};

struct Journal {
    mutable std::mutex lock;
    std::vector<std::string> steps;

    void add(const std::string& step)        {std::lock_guard guard(this->lock); this->steps.push_back(step);};
    std::vector<std::string> get(void) const {std::lock_guard guard(this->lock); return this->steps;};
};

class GuardTest: public ::testing::Test {
    protected:
        World _world;
        Journal _journal;

        xnote::guard::WipeSteps steps(void)
        {
            xnote::guard::WipeSteps out;

            out.announce = [this]() {this->_journal.add("announce");};
            out.zero = [this]() {this->_journal.add("zero");};
            out.revoke = [this]() {this->_journal.add("revoke");};
            out.close = [this]() {this->_journal.add("close");};
            out.lock = [this](const std::string& id) {this->_journal.add("lock " + id);};
            return out;
        }

        std::unique_ptr<xnote::guard::Guard> make(const xnote::guard::GuardConfig& config = {})
        {
            return std::make_unique<xnote::guard::Guard>(config, this->steps(), this->_world.sources());
        }

        // ticks every second for the given time, beating every 5 s when asked (the page is alive)
        void run(xnote::guard::Guard& guard, const std::chrono::seconds time, const bool beat = true)
        {
            for (std::chrono::seconds t = 0s; t < time; t += 1s) {
                this->_world.advance(1s);
                if (beat && t.count() % 5 == 0) guard.beat();
                guard.tick();
            }
        }
};

const std::vector<std::string> WIPED = {"announce", "zero", "revoke"};

} // namespace

/* ------------------------------- arming ------------------------------- */

TEST_F(GuardTest, NotArmedByDefault) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    EXPECT_FALSE(guard->armed());
    EXPECT_EQ(guard->watched(), 0u);
    this->_world.screen = true;
    this->_world.suspended += 1h;
    this->run(*guard, 120s, false);
    EXPECT_FALSE(guard->wiped());
    EXPECT_TRUE(this->_journal.get().empty());
}

TEST_F(GuardTest, ASealedBaseThatIsNotSensitiveDoesNotArm) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    guard->opened("b-2", "/home/user.example/b-2", false);
    EXPECT_FALSE(guard->armed());
    EXPECT_EQ(guard->watched(), 1u);
    this->run(*guard, 60s, false);
    EXPECT_FALSE(guard->wiped());
    EXPECT_EQ(guard->panic(), 1u); // panic closes it anyway
}

TEST_F(GuardTest, TheSensitiveHookRunsForSensitiveBasesOnly) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();
    int calls = 0;

    guard->setOnSensitive([&calls]() {++calls;});
    guard->opened("b-2", "/home/user.example/b-2", false);
    EXPECT_EQ(calls, 0);
    guard->opened("b-1", "/media/key/b-1", true);
    EXPECT_EQ(calls, 1);
}

TEST_F(GuardTest, ClosingTheLastSensitiveBaseDisarms) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    guard->opened("b-1", "/media/key/b-1", true);
    EXPECT_TRUE(guard->armed());
    guard->closed("b-1");
    guard->closed("b-unknown");
    EXPECT_FALSE(guard->armed());
    this->run(*guard, 60s, false);
    EXPECT_FALSE(guard->wiped());
}

/* ------------------------------- heartbeat ------------------------------- */

TEST_F(GuardTest, HeartbeatLossWipesAfterTheTtl) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    guard->opened("b-1", "/media/key/b-1", true);
    this->_world.advance(19s);
    guard->tick();
    EXPECT_FALSE(guard->wiped());
    this->_world.advance(1s);
    guard->tick();
    EXPECT_TRUE(guard->wiped());
    EXPECT_EQ(guard->reason(), Reason::Heartbeat);
    EXPECT_EQ(this->_journal.get(), WIPED);
    EXPECT_FALSE(guard->armed());
    EXPECT_EQ(guard->watched(), 0u);
}

TEST_F(GuardTest, BeatsKeepTheBaseAlive) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    guard->opened("b-1", "/media/key/b-1", true);
    this->run(*guard, 300s);
    EXPECT_FALSE(guard->wiped());
}

TEST_F(GuardTest, ABeatOfAPairedDeviceKeepsNothingAlive) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();
    xnote::server::Router router;
    xnote::server::Request request;

    guard->install(router);
    request.method = xnote::server::Method::Post;
    request.path = "/api/v1/heartbeat";
    request.remote = true;
    guard->opened("b-1", "/media/key/b-1", true);
    for (int beat = 0; beat < 4; beat++) {
        this->_world.advance(5s);
        EXPECT_EQ(router.dispatch(request).status, 200);
        guard->tick();
    }
    EXPECT_TRUE(guard->wiped());
    EXPECT_EQ(guard->reason(), Reason::Heartbeat);
}

TEST_F(GuardTest, AnotherUnlockCountsAsABeat) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    guard->opened("b-1", "/media/key/b-1", true);
    this->_world.advance(15s);
    guard->opened("b-2", "/home/user.example/b-2", true);
    this->_world.advance(15s);
    guard->tick();
    EXPECT_FALSE(guard->wiped());
}

/* ------------------------------- idle ------------------------------- */

TEST_F(GuardTest, IdleWipesWithoutAnyRequest) {
    xnote::guard::GuardConfig config;

    config.idle = 60s;
    std::unique_ptr<xnote::guard::Guard> guard = this->make(config);
    guard->opened("b-1", "/media/key/b-1", true);
    this->run(*guard, 59s);
    EXPECT_FALSE(guard->wiped());
    this->run(*guard, 1s);
    EXPECT_EQ(guard->reason(), Reason::Idle);
}

TEST_F(GuardTest, RequestsOfThePageButNotTheBeatsMoveTheIdleDeadline) {
    xnote::guard::GuardConfig config;
    xnote::server::Request beat;
    xnote::server::Request read;

    config.idle = 60s;
    beat.method = xnote::server::Method::Post;
    beat.path = "/api/v1/heartbeat";
    read.path = "/api/v1/b/main/pages";
    std::unique_ptr<xnote::guard::Guard> guard = this->make(config);
    guard->opened("b-1", "/media/key/b-1", true);
    this->run(*guard, 50s);
    guard->observe(read);
    this->run(*guard, 50s);
    EXPECT_FALSE(guard->wiped());
    guard->observe(beat);
    this->run(*guard, 10s);
    EXPECT_EQ(guard->reason(), Reason::Idle);
}

TEST_F(GuardTest, IdleCanLockInsteadOfWiping) {
    xnote::guard::GuardConfig config;

    config.idle = 60s;
    config.idleAction = xnote::guard::Action::Lock;
    std::unique_ptr<xnote::guard::Guard> guard = this->make(config);
    guard->opened("b-1", "/media/key/b-1", true);
    guard->opened("b-2", "/home/user.example/b-2", false);
    this->run(*guard, 60s);
    EXPECT_FALSE(guard->wiped());
    EXPECT_EQ(this->_journal.get(), (std::vector<std::string>{"lock b-1", "lock b-2"}));
    EXPECT_FALSE(guard->armed());
    EXPECT_EQ(guard->watched(), 0u);
}

TEST_F(GuardTest, IdleOff) {
    xnote::guard::GuardConfig config;

    config.idle = 0s;
    std::unique_ptr<xnote::guard::Guard> guard = this->make(config);
    guard->opened("b-1", "/media/key/b-1", true);
    this->run(*guard, 3600s);
    EXPECT_FALSE(guard->wiped());
}

/* ------------------------------- sleep, screen lock, unplug ------------------------------- */

TEST_F(GuardTest, SleepWipes) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    guard->opened("b-1", "/media/key/b-1", true);
    this->run(*guard, 5s);
    this->_world.suspended += 40min;
    this->run(*guard, 1s);
    EXPECT_EQ(guard->reason(), Reason::Sleep);
}

TEST_F(GuardTest, ASleepBeforeTheUnlockIsNotASleep) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    this->_world.suspended += 2h;
    guard->opened("b-1", "/media/key/b-1", true);
    this->run(*guard, 10s);
    EXPECT_FALSE(guard->wiped());
}

TEST_F(GuardTest, ScreenLockWipes) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    guard->opened("b-1", "/media/key/b-1", true);
    this->run(*guard, 3s);
    this->_world.screen = true;
    this->run(*guard, 1s);
    EXPECT_EQ(guard->reason(), Reason::ScreenLock);
}

TEST_F(GuardTest, UnknownScreenStateNeverWipes) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    this->_world.screen = std::nullopt;
    guard->opened("b-1", "/media/key/b-1", true);
    this->run(*guard, 30s);
    EXPECT_FALSE(guard->wiped());
}

TEST_F(GuardTest, UnplugWipes) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    guard->opened("b-1", "/media/key/b-1", true);
    this->run(*guard, 3s);
    this->_world.devices.erase("/media/key/b-1");
    this->run(*guard, 1s);
    EXPECT_EQ(guard->reason(), Reason::Unplug);
}

TEST_F(GuardTest, DisabledTriggersStayQuiet) {
    xnote::guard::GuardConfig config;

    config.sleep = false;
    config.screenLock = false;
    config.unplug = false;
    std::unique_ptr<xnote::guard::Guard> guard = this->make(config);
    guard->opened("b-1", "/media/key/b-1", true);
    this->run(*guard, 3s);
    this->_world.suspended += 1h;
    this->_world.screen = true;
    this->_world.devices.clear();
    this->run(*guard, 10s);
    EXPECT_FALSE(guard->wiped());
}

/* ------------------------------- panic and the wipe ------------------------------- */

TEST_F(GuardTest, PanicWipesEvenUnarmedAndCountsTheBases) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    guard->opened("b-1", "/media/key/b-1", true);
    guard->opened("b-2", "/home/user.example/b-2", false);
    EXPECT_EQ(guard->panic(), 2u);
    EXPECT_EQ(guard->reason(), Reason::Panic);
    EXPECT_EQ(this->_journal.get(), WIPED);
    EXPECT_EQ(guard->panic(), 2u); // idempotent: the same answer, nothing run again
    EXPECT_FALSE(guard->wipe(Reason::Signal));
    EXPECT_EQ(this->_journal.get(), WIPED);
}

TEST_F(GuardTest, CloseComesAfterTheDelayAndOnce) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    (void)guard->panic();
    guard->tick();
    this->_world.advance(1999ms);
    guard->tick();
    EXPECT_EQ(this->_journal.get(), WIPED);
    this->_world.advance(1ms);
    guard->tick();
    guard->tick();
    EXPECT_EQ(this->_journal.get(), (std::vector<std::string>{"announce", "zero", "revoke", "close"}));
}

TEST_F(GuardTest, NothingIsWatchedAfterAWipe) {
    std::unique_ptr<xnote::guard::Guard> guard = this->make();

    (void)guard->panic();
    guard->opened("b-1", "/media/key/b-1", true);
    EXPECT_FALSE(guard->armed());
    EXPECT_EQ(guard->watched(), 0u);
}

TEST_F(GuardTest, TheThreadWipesOnItsOwn) {
    xnote::guard::GuardConfig config;

    config.tick = 5ms;
    config.closeDelay = 0ms;
    std::unique_ptr<xnote::guard::Guard> guard = this->make(config);
    guard->opened("b-1", "/media/key/b-1", true);
    guard->start();
    guard->start(); // once
    this->_world.advance(21s);

    const std::chrono::steady_clock::time_point limit = std::chrono::steady_clock::now() + 10s;
    while (this->_journal.get().size() < 4 && std::chrono::steady_clock::now() < limit)
        std::this_thread::sleep_for(5ms);
    guard->stop();
    guard->stop();
    EXPECT_EQ(guard->reason(), Reason::Heartbeat);
    EXPECT_EQ(this->_journal.get().size(), 4u);
}
