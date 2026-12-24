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
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Verbose
#include <utils/utils.hpp>
#include "xnote/server/ServerType.hpp"
#include "xnote/server/Router.hpp"
#include "xnote/api/wire/Json.hpp"
#include "xnote/guard/System.hpp"
#include "xnote/guard/Guard.hpp"
#include <condition_variable>
#include <stop_token>
#include <filesystem>
#include <functional>
#include <optional>
#include <utility>
#include <cstddef>
#include <chrono>
#include <string>
#include <thread>
#include <vector>
#include <mutex>

/* ------------------------------- helpers ------------------------------- */

namespace {

// the system probe for each source left empty
xnote::guard::Sources complete(xnote::guard::Sources sources)
{
    const xnote::guard::Sources system = xnote::guard::system::sources();

    if (!sources.now) sources.now = system.now;
    if (!sources.suspended) sources.suspended = system.suspended;
    if (!sources.screenLocked) sources.screenLocked = system.screenLocked;
    if (!sources.device) sources.device = system.device;
    return sources;
}

// the steps of the caller, its close replaced by the delayed one of the guard
xnote::guard::WipeSteps wrap(xnote::guard::WipeSteps steps, std::function<void(void)> close)
{
    steps.close = std::move(close);
    return steps;
}

} // namespace

/* ------------------------------- Guard --------------------------------- */

xnote::guard::Guard::Guard(const xnote::guard::GuardConfig& config, xnote::guard::WipeSteps steps, xnote::guard::Sources sources)
: _config{config},
  _sources{complete(std::move(sources))},
  _close{std::move(steps.close)},
  _wipe{wrap(std::move(steps), [this]() {this->scheduleClose_();})}, // the page loads /neutral first: the real close comes from tick
  _heartbeat{config.heartbeatTtl},
  _idle{config.idle},
  _sleep{config.sleepJump}
{
    /* Nothing */
}

xnote::guard::Guard::~Guard() noexcept
{
    this->stop();
}

void xnote::guard::Guard::scheduleClose_(void)
{
    const std::chrono::steady_clock::time_point now = this->now_();
    std::lock_guard lock(this->_lock);

    this->_closeAt = now + this->_config.closeDelay;
}

bool xnote::guard::Guard::armed_(void) const
{
    for (const auto &[id, watched]: this->_watched)
        if (watched.sensitive) return true;
    return false;
}

void xnote::guard::Guard::arm_(const std::chrono::steady_clock::time_point now)
{
    this->_heartbeat.arm(now);
    this->_idle.arm(now);
    this->_sleep.reset();
    this->_screen.reset();
}

void xnote::guard::Guard::disarm_(void)
{
    this->_heartbeat.disarm();
    this->_idle.disarm();
    this->_sleep.reset();
    this->_screen.reset();
}

void xnote::guard::Guard::lockAll_(void)
{
    std::vector<std::string> ids;

    {
        std::lock_guard lock(this->_lock);

        for (const auto &[id, watched]: this->_watched)
            ids.push_back(id);
    }
    for (const std::string& id: ids) {
        this->_wipe.lock(id);
        this->closed(id); // the lock step may say it too: closed is idempotent
    }
}

/* thread */

void xnote::guard::Guard::start(void)
{
    if (this->_thread.joinable()) return;
    this->_thread = std::jthread([this](const std::stop_token token) {
        while (!token.stop_requested()) {
            try {
                this->tick();
            } catch (...) { // a probe that throws must not end the watchdog
                onDebugVerbose("guard: a tick failed");
            }
            std::unique_lock lock(this->_sleepLock);
            (void)this->_wake.wait_for(lock, token, this->_config.tick, []() {return false;});
        }
    });
}

void xnote::guard::Guard::stop(void) noexcept
{
    if (!this->_thread.joinable()) return;
    this->_thread.request_stop();
    this->_thread.join();
}

void xnote::guard::Guard::tick(void)
{
    const std::chrono::steady_clock::time_point now = this->now_();
    std::function<void(void)> close;
    std::optional<std::chrono::nanoseconds> suspended;
    std::optional<bool> screen;
    std::optional<xnote::guard::Reason> reason;
    xnote::guard::Action action = xnote::guard::Action::Wipe;

    {
        std::lock_guard lock(this->_lock);

        if (this->_closeAt.has_value() && !this->_closed && now >= *this->_closeAt) {
            this->_closed = true;
            close = this->_close;
        }
        if (this->_wipe.done() || !this->armed_()) {
            if (!close) return;
        }
    }
    if (close) {
        try {
            close();
        } catch (...) {
            onDebugVerbose("guard: the close step failed");
        }
        return;
    }
    // the probes may block (a session bus that answers late): read without the lock, the page's beats never wait for them
    if (this->_config.sleep) suspended = this->_sources.suspended();
    if (this->_config.screenLock) screen = this->_sources.screenLocked();
    {
        std::lock_guard lock(this->_lock);

        if (this->_wipe.done() || !this->armed_()) return;
        const bool slept = suspended.has_value() && this->_sleep.check(*suspended); // every tick: the base line moves
        const bool locked = this->_screen.check(screen);

        if (this->_heartbeat.expired(now)) reason = xnote::guard::Reason::Heartbeat;
        else if (slept) reason = xnote::guard::Reason::Sleep;
        else if (locked) reason = xnote::guard::Reason::ScreenLock;
        else if (this->_config.unplug && this->_unplug.check(this->_sources.device).has_value()) reason = xnote::guard::Reason::Unplug;
        else if (this->_idle.expired(now)) {
            reason = xnote::guard::Reason::Idle;
            action = this->_config.idleAction;
        }
    }
    if (!reason.has_value()) return;
    if (action == xnote::guard::Action::Lock) this->lockAll_();
    else (void)this->wipe(*reason);
}

/* bases */

void xnote::guard::Guard::opened(const std::string& id, const std::filesystem::path& folder, const bool sensitive)
{
    const std::chrono::steady_clock::time_point now = this->now_();

    {
        std::lock_guard lock(this->_lock);
        const bool first = !this->armed_();

        if (this->_wipe.done()) return; // no session any more: nothing can be unlocked after a wipe
        this->_watched[id] = xnote::guard::Watched{id, folder, sensitive, std::nullopt};
        if (!sensitive) return;
        if (first) this->arm_(now);
        else {
            this->_heartbeat.feed(now); // the unlock counts as a beat
            this->_idle.feed(now);
        }
        if (this->_config.unplug) this->_unplug.add(id, folder, this->_sources.device);
    }
    if (this->_onSensitive) this->_onSensitive();
}

void xnote::guard::Guard::closed(const std::string& id)
{
    std::lock_guard lock(this->_lock);

    this->_watched.erase(id);
    this->_unplug.remove(id);
    if (!this->armed_()) this->disarm_();
}

/* page */

void xnote::guard::Guard::beat(void)
{
    const std::chrono::steady_clock::time_point now = this->now_();
    std::lock_guard lock(this->_lock);

    this->_heartbeat.feed(now);
}

void xnote::guard::Guard::touch(void)
{
    const std::chrono::steady_clock::time_point now = this->now_();
    std::lock_guard lock(this->_lock);

    this->_idle.feed(now);
}

std::size_t xnote::guard::Guard::panic(void)
{
    (void)this->wipe(xnote::guard::Reason::Panic);
    std::lock_guard lock(this->_lock);

    return this->_wiped;
}

/* wipe */

bool xnote::guard::Guard::wipe(const xnote::guard::Reason reason)
{
    std::size_t count = 0;

    {
        std::lock_guard lock(this->_lock);

        if (this->_wipe.done()) return false;
        count = this->_watched.size();
    }
    if (!this->_wipe.run(reason)) return false; // another caller wiped first (run waited for its end)
    std::lock_guard lock(this->_lock);

    this->_wiped = count;
    for (const auto &[id, watched]: this->_watched)
        this->_unplug.remove(id);
    this->_watched.clear();
    this->disarm_();
    return true;
}

/* routes */

void xnote::guard::Guard::install(xnote::server::Router& router)
{
    router.add(xnote::server::Method::Post, "/api/v1/heartbeat", [this](const xnote::server::Request& request) {return this->heartbeatRoute(request);});
    router.add(xnote::server::Method::Post, "/api/v1/panic", [this](const xnote::server::Request& request) {return this->panicRoute(request);});
}

xnote::server::Response xnote::guard::Guard::heartbeatRoute(const xnote::server::Request& request)
{
    xnote::server::Response response;

    // The page watched is the one of this computer: the worker of a paired device beats with nobody in front of it
    if (!request.remote) this->beat();
    response.body = xnote::api::Json::data("{\"ttl\":" + std::to_string(this->_config.heartbeatTtl.count()) + "}", 0);
    return response;
}

xnote::server::Response xnote::guard::Guard::panicRoute(_unused const xnote::server::Request& request)
{
    xnote::server::Response response;
    const std::size_t wiped = this->panic();

    response.body = xnote::api::Json::data("{\"wiped\":" + std::to_string(wiped) + "}", 0);
    return response;
}

void xnote::guard::Guard::observe(const xnote::server::Request& request)
{
    if (request.method == xnote::server::Method::Post && request.path == "/api/v1/heartbeat") return; // the worker beats while the user is away
    this->touch();
}

/* state */

bool xnote::guard::Guard::armed(void) const
{
    std::lock_guard lock(this->_lock);

    return !this->_wipe.done() && this->armed_();
}

std::size_t xnote::guard::Guard::watched(void) const
{
    std::lock_guard lock(this->_lock);

    return this->_watched.size();
}
