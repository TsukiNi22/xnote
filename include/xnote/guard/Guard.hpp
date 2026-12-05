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
##  @file Guard.hpp

File Description:
##  The guard: watches the unlocked sensitive bases and starts the wipe (panic, heartbeat, idle, unplug, sleep, screen lock)
\**************************************************************/

#ifndef GUARD_H
    #define GUARD_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>          // _cold, _hot, _nodiscard
    #include "../server/ServerType.hpp" // xnote::server::Request, Response
    #include "../server/Router.hpp"     // xnote::server::Router
    #include "ScreenLock.hpp"           // xnote::guard::ScreenLock
    #include "GuardType.hpp"            // GuardConfig, WipeSteps, Sources, Watched, Reason
    #include "SleepJump.hpp"            // xnote::guard::SleepJump
    #include "Watchdog.hpp"             // xnote::guard::Watchdog
    #include "Unplug.hpp"               // xnote::guard::Unplug
    #include "Wipe.hpp"                 // xnote::guard::Wipe
    #include <condition_variable>       // std::condition_variable_any
    #include <filesystem>               // std::filesystem::path
    #include <functional>               // std::function
    #include <optional>                 // std::optional
    #include <utility>                  // std::move
    #include <cstddef>                  // std::size_t
    #include <chrono>                   // std::chrono::steady_clock
    #include <string>                   // std::string
    #include <thread>                   // std::jthread
    #include <mutex>                    // std::mutex
    #include <map>                      // std::map

namespace xnote::guard { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Thread safe. The triggers are armed while at least one sensitive base is unlocked (opened with sensitive = true); panic
// and signals wipe always. The thread ticks every config.tick; tick() can be called by hand (tests: no thread, fake sources).
// After a wipe every trigger is disarmed for good and close comes config.closeDelay later (the page loads /neutral first).
class Guard {
    private:
        xnote::guard::GuardConfig _config;
        xnote::guard::Sources _sources;
        std::function<void(void)> _close; // the close step of the caller, run by tick after the delay
        std::function<void(void)> _onSensitive; // each time a sensitive base is opened (the assets turn no-store)
        xnote::guard::Wipe _wipe;

        mutable std::mutex _lock; // everything below
        std::map<std::string, xnote::guard::Watched> _watched; // unlocked sealed or sensitive bases, by id
        xnote::guard::Watchdog _heartbeat;
        xnote::guard::Watchdog _idle;
        xnote::guard::SleepJump _sleep;
        xnote::guard::ScreenLock _screen;
        xnote::guard::Unplug _unplug;
        std::size_t _wiped = 0; // bases closed by the wipe
        std::optional<std::chrono::steady_clock::time_point> _closeAt; // set by the wipe
        bool _closed = false;

        std::mutex _sleepLock; // the thread's wait
        std::condition_variable_any _wake;
        std::jthread _thread;

        // ---------- Pre-Function -------- //
        _cold void scheduleClose_(void); // the close step of the wipe: the caller's close, closeDelay later
        _hot _nodiscard bool armed_(void) const; // a sensitive base is unlocked (_lock held)
        _cold void arm_(const std::chrono::steady_clock::time_point now); // first sensitive base: the triggers start (_lock held)
        _cold void disarm_(void); // no sensitive base left (_lock held)
        _cold void lockAll_(void); // the lock action: every watched base locked through the lock step

    public:
        // ---------- Pre-Function -------- //
        /* thread */
        _cold void start(void); // the watchdog thread (once)
        _cold void stop(void) noexcept; // ends the thread; a pending close is dropped (the app stops anyway)
        _hot void tick(void); // one look at every trigger, and the close after a wipe

        /* bases */
        _cold void opened(const std::string& id, const std::filesystem::path& folder, const bool sensitive); // an unlocked sealed or sensitive base (the unlock counts as a beat)
        _cold void closed(const std::string& id); // locked or closed: no more watched

        /* page */
        _hot void beat(void); // POST /heartbeat
        _hot void touch(void); // a request of the page: the idle deadline moves
        _cold std::size_t panic(void); // POST /panic: the wipe; the number of bases closed by it

        /* wipe */
        _cold bool wipe(const xnote::guard::Reason reason); // the one entry point of every trigger; true for the call that wiped

        /* routes */
        _cold void install(xnote::server::Router& router); // POST /api/v1/heartbeat and POST /api/v1/panic; the guard must outlive the router
        _hot _nodiscard xnote::server::Response heartbeatRoute(const xnote::server::Request& request);
        _cold _nodiscard xnote::server::Response panicRoute(const xnote::server::Request& request);
        _hot void observe(const xnote::server::Request& request); // the request hook of the server: every routed request but the heartbeat is activity

        /* state */
        _hot _nodiscard bool armed(void) const;
        _hot _nodiscard std::size_t watched(void) const;

        // ------------ Function ---------- //
        _hot _nodiscard inline std::chrono::steady_clock::time_point now_(void) const {return this->_sources.now();};

        /* getter */
        _hot _nodiscard inline bool wiped(void) const noexcept                         {return this->_wipe.done();};
        _cold _nodiscard inline std::optional<xnote::guard::Reason> reason(void) const {return this->_wipe.reason();};
        _cold _nodiscard inline const xnote::guard::GuardConfig& getConfig(void) const {return this->_config;};

        /* setter */
        _cold inline void setOnSensitive(std::function<void(void)> hook) {this->_onSensitive = std::move(hook);}; // before the first opened: not thread safe; must not throw

        // ------------ Operator ---------- //
        Guard& operator=(const Guard& other) = delete;
        Guard& operator=(Guard&& other) = delete;

        // ---------- Constructor --------- //
        Guard(const xnote::guard::GuardConfig& config, xnote::guard::WipeSteps steps, xnote::guard::Sources sources); // an empty source is the system one

        Guard(const Guard& other) = delete;
        Guard(Guard&& other) = delete;

        // ----------- Destructor --------- //
        ~Guard() noexcept; // stop
};

} // namespace end
#endif /* GUARD_H */
