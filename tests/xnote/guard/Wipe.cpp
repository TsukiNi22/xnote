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
##  @file Wipe.cpp

File Description:
##  Tests of the wipe orchestration: fixed order, run once, failed steps, threads, lock path
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/guard/GuardType.hpp"
#include "xnote/guard/Wipe.hpp"
#include <gtest/gtest.h>
#include <optional>
#include <chrono>
#include <atomic>
#include <future>
#include <string>
#include <thread>
#include <vector>
#include <mutex>

/* ------------------------------- helpers ------------------------------- */

namespace {

// the steps write their name in a shared journal
struct Journal {
    std::mutex lock;
    std::vector<std::string> steps;

    void add(const std::string& name)
    {
        std::lock_guard guard(this->lock);

        this->steps.push_back(name);
    };
};

xnote::guard::WipeSteps record(Journal& journal)
{
    xnote::guard::WipeSteps steps;

    steps.announce = [&journal]() {journal.add("announce");};
    steps.zero = [&journal]() {journal.add("zero");};
    steps.revoke = [&journal]() {journal.add("revoke");};
    steps.close = [&journal]() {journal.add("close");};
    steps.lock = [&journal](const std::string& id) {journal.add("lock " + id);};
    return steps;
}

} // namespace

/* ------------------------------- wipe ------------------------------- */

TEST(Wipe, NothingDoneByDefault) {
    xnote::guard::Wipe wipe({});

    EXPECT_FALSE(wipe.done());
    EXPECT_FALSE(wipe.reason().has_value());
    EXPECT_EQ(wipe.failures(), 0u);
}

TEST(Wipe, RunsTheStepsInTheFixedOrder) {
    Journal journal;
    xnote::guard::Wipe wipe(record(journal));

    EXPECT_TRUE(wipe.run(xnote::guard::Reason::Panic));
    EXPECT_EQ(journal.steps, (std::vector<std::string>{"announce", "zero", "revoke", "close"}));
    EXPECT_TRUE(wipe.done());
    EXPECT_EQ(wipe.reason(), xnote::guard::Reason::Panic);
}

TEST(Wipe, SecondRunDoesNothingAndKeepsTheFirstReason) {
    Journal journal;
    xnote::guard::Wipe wipe(record(journal));

    EXPECT_TRUE(wipe.run(xnote::guard::Reason::Heartbeat));
    EXPECT_FALSE(wipe.run(xnote::guard::Reason::Panic));
    EXPECT_EQ(journal.steps.size(), 4u);
    EXPECT_EQ(wipe.reason(), xnote::guard::Reason::Heartbeat);
}

TEST(Wipe, EmptyStepsAreSkipped) {
    xnote::guard::WipeSteps steps;
    bool revoked = false;

    steps.revoke = [&revoked]() {revoked = true;};
    xnote::guard::Wipe wipe(std::move(steps));
    EXPECT_TRUE(wipe.run(xnote::guard::Reason::Idle));
    EXPECT_TRUE(revoked);
    EXPECT_EQ(wipe.failures(), 0u);
}

TEST(Wipe, AFailedStepDoesNotStopTheNextOnes) {
    Journal journal;
    xnote::guard::WipeSteps steps = record(journal);

    steps.announce = []() {throw utils::exception::ErrorException(utils::exception::InternalCode::UndefinedCall, "no stream");};
    steps.zero = []() {throw 42;};
    xnote::guard::Wipe wipe(std::move(steps));
    EXPECT_TRUE(wipe.run(xnote::guard::Reason::Unplug));
    EXPECT_EQ(journal.steps, (std::vector<std::string>{"revoke", "close"}));
    EXPECT_EQ(wipe.failures(), 2u);
}

TEST(Wipe, ConcurrentCallersWipeOnceAndReturnAfterTheEnd) {
    std::atomic<int> zeroes = 0;
    std::atomic<bool> finished = false;
    xnote::guard::WipeSteps steps;

    steps.zero = [&]() {
        ++zeroes;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    };
    steps.close = [&]() {finished = true;};
    xnote::guard::Wipe wipe(std::move(steps));
    std::vector<std::future<bool>> calls;

    for (int i = 0; i < 8; ++i)
        calls.push_back(std::async(std::launch::async, [&wipe, &finished]() {
            const bool did = wipe.run(xnote::guard::Reason::Panic);

            EXPECT_TRUE(finished.load()); // every caller sees a complete wipe
            return did;
        }));
    int winners = 0;
    for (std::future<bool>& call: calls) {
        ASSERT_EQ(call.wait_for(std::chrono::seconds(10)), std::future_status::ready);
        winners += call.get() ? 1 : 0;
    }
    EXPECT_EQ(winners, 1);
    EXPECT_EQ(zeroes.load(), 1);
}

TEST(Wipe, LockRunsTheLockStepUntilTheWipe) {
    Journal journal;
    xnote::guard::Wipe wipe(record(journal));

    wipe.lock("b-0123456789ab");
    EXPECT_EQ(journal.steps, (std::vector<std::string>{"lock b-0123456789ab"}));
    EXPECT_FALSE(wipe.done()); // a lock is not a wipe
    (void)wipe.run(xnote::guard::Reason::Panic);
    wipe.lock("b-0123456789ab");
    EXPECT_EQ(journal.steps.size(), 5u);
}

TEST(Wipe, AFailedLockIsCounted) {
    xnote::guard::WipeSteps steps;

    steps.lock = [](const std::string& id) {throw utils::exception::ErrorException(utils::exception::InternalCode::UndefinedCall, id);};
    xnote::guard::Wipe wipe(std::move(steps));
    wipe.lock("b-1");
    EXPECT_EQ(wipe.failures(), 1u);
}
