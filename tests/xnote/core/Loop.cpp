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
##  @file Loop.cpp

File Description:
##  Unit tests of the run loop of the app: start, window, wait, stop (fake server and fake windows)
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/core/app/Signals.hpp"
#include "xnote/window/IWindow.hpp"
#include "xnote/core/app/App.hpp"
#include <condition_variable>
#include <gtest/gtest.h>
#include <functional>
#include <algorithm>
#include <csignal>
#include <sstream>
#include <thread>
#include <chrono>
#include <string>
#include <vector>
#include <mutex>

// Calls of a run, in order
struct Journal {
    std::mutex mutex;
    std::vector<std::string> calls;

    void add(const std::string& call)
    {
        std::lock_guard<std::mutex> lock(this->mutex);
        this->calls.push_back(call);
    }
    std::vector<std::string> get(void)
    {
        std::lock_guard<std::mutex> lock(this->mutex);
        return this->calls;
    }
};

// Fake server: the three steps are in the journal
static xnote::core::Service fakeService(Journal& journal, const std::string& url = "http://127.0.0.1:1/?t=x")
{
    return {
        [&journal]() {journal.add("start");},
        [&journal, url]() {journal.add("url"); return url;},
        [&journal]() {journal.add("stop");},
    };
}

// Fake window: tracked (the user closes it) or not (a browser)
class FakeWindow final: public xnote::window::IWindow {
    private:
        Journal& _journal;
        bool _tracked;
        std::mutex _mutex;
        std::condition_variable _cv;
        bool _closed = false;
    public:
        std::string opened;
        bool failOpen = false;

        void open(const std::string& url) override
        {
            this->_journal.add("open");
            if (this->failOpen) throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowOpenFailed, "no display");
            this->opened = url;
        }
        void wait(void) override
        {
            this->_journal.add("wait");
            std::unique_lock<std::mutex> lock(this->_mutex);
            this->_cv.wait(lock, [this]() {return this->_closed;});
        }
        void close(void) noexcept override
        {
            this->_journal.add("close");
            {
                std::lock_guard<std::mutex> lock(this->_mutex);
                this->_closed = true;
            }
            this->_cv.notify_all();
        }
        bool tracksClose(void) const noexcept override {return this->_tracked;};
        std::string name(void) const override          {return "fake window";};

        FakeWindow(Journal& journal, const bool tracked): _journal(journal), _tracked(tracked) {}
};

// requestStop a little later, from another thread
static std::jthread stopLater(xnote::core::App& app, const int ms = 100)
{
    return std::jthread([&app, ms]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
        app.requestStop();
    });
}

/* ------------------------------- App::loop ------------------------------- */

TEST(Loop, NoWindowPrintsTheAddress) {
    xnote::core::App app;
    Journal journal;
    std::ostringstream out;

    xnote::core::clear_stop_signal();
    std::jthread stopper = stopLater(app);
    app.loop(fakeService(journal, "http://127.0.0.1:4242/?t=abc"), nullptr, out);
    EXPECT_EQ(out.str(), "http://127.0.0.1:4242/?t=abc\n");
    EXPECT_EQ(journal.get(), (std::vector<std::string>{"start", "url", "stop"}));
}

TEST(Loop, UntrackedWindowIsOpenedThenWaitsForTheStop) {
    xnote::core::App app;
    Journal journal;
    FakeWindow window(journal, false);
    std::ostringstream out;

    xnote::core::clear_stop_signal();
    std::jthread stopper = stopLater(app);
    app.loop(fakeService(journal), &window, out);
    EXPECT_EQ(window.opened, "http://127.0.0.1:1/?t=x");
    EXPECT_EQ(journal.get(), (std::vector<std::string>{"start", "url", "open", "stop"})); // no wait, no close
    EXPECT_TRUE(out.str().empty());
}

TEST(Loop, TrackedWindowClosedEndsTheRun) {
    xnote::core::App app;
    Journal journal;
    FakeWindow window(journal, true);
    std::ostringstream out;

    xnote::core::clear_stop_signal();
    std::jthread closer([&window]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        window.close(); // the user closes the window
    });
    app.loop(fakeService(journal), &window, out);
    const std::vector<std::string> calls = journal.get();

    ASSERT_GE(calls.size(), 5u);
    EXPECT_EQ(calls[0], "start");
    EXPECT_EQ(calls[1], "url");
    EXPECT_EQ(calls[2], "open");
    EXPECT_EQ(calls.back(), "stop");
}

TEST(Loop, StopRequestClosesATrackedWindow) {
    xnote::core::App app;
    Journal journal;
    FakeWindow window(journal, true);
    std::ostringstream out;

    xnote::core::clear_stop_signal();
    std::jthread stopper = stopLater(app);
    app.loop(fakeService(journal), &window, out);
    const std::vector<std::string> calls = journal.get();

    EXPECT_NE(std::find(calls.begin(), calls.end(), "close"), calls.end()); // the window was closed by the loop
    EXPECT_EQ(calls.back(), "stop");
}

TEST(Loop, SignalEndsTheRun) {
    xnote::core::App app;
    Journal journal;
    std::ostringstream out;

    xnote::core::clear_stop_signal();
    xnote::core::install_stop_signals();
    std::jthread signaller([]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::raise(SIGTERM);
    });
    app.loop(fakeService(journal), nullptr, out);
    xnote::core::restore_stop_signals();
    xnote::core::clear_stop_signal();
    EXPECT_EQ(journal.get(), (std::vector<std::string>{"start", "url", "stop"}));
}

TEST(Loop, StopBeforeTheLoopEndsAtOnce) {
    xnote::core::App app;
    Journal journal;
    std::ostringstream out;

    xnote::core::clear_stop_signal();
    app.requestStop(); // already asked
    app.loop(fakeService(journal), nullptr, out);
    EXPECT_EQ(journal.get(), (std::vector<std::string>{"start", "url", "stop"}));
}

TEST(Loop, FailedOpenPrintsTheAddressAndGoesOn) {
    xnote::core::App app;
    Journal journal;
    FakeWindow window(journal, false);
    std::ostringstream out;

    window.failOpen = true;
    xnote::core::clear_stop_signal();
    std::jthread stopper = stopLater(app);
    EXPECT_NO_THROW(app.loop(fakeService(journal, "http://127.0.0.1:9/?t=z"), &window, out));
    EXPECT_NE(out.str().find("fake window could not be opened"), std::string::npos);
    EXPECT_NE(out.str().find("Open this address by hand:\nhttp://127.0.0.1:9/?t=z"), std::string::npos);
    EXPECT_EQ(journal.get().back(), "stop");
}

TEST(Loop, StopIsCalledWhenTheUrlFails) {
    xnote::core::App app;
    Journal journal;
    std::ostringstream out;
    xnote::core::Service service = fakeService(journal);

    service.launchUrl = [&journal]() -> std::string {
        journal.add("url");
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowOpenFailed, "no ticket");
    };
    EXPECT_THROW(app.loop(service, nullptr, out), utils::exception::ErrorException);
    EXPECT_EQ(journal.get(), (std::vector<std::string>{"start", "url", "stop"}));
}

TEST(Loop, StartErrorSkipsTheStop) {
    xnote::core::App app;
    Journal journal;
    std::ostringstream out;
    xnote::core::Service service = fakeService(journal);

    service.start = [&journal]() {
        journal.add("start");
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowOpenFailed, "port taken");
    };
    EXPECT_THROW(app.loop(service, nullptr, out), utils::exception::ErrorException); // nothing started: nothing to stop
    EXPECT_EQ(journal.get(), (std::vector<std::string>{"start"}));
}
