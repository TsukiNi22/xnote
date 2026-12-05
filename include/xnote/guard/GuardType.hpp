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
##  @file GuardType.hpp

File Description:
##  Types of the guard: reasons, actions, configuration, wipe steps, clock and probes
\**************************************************************/

#ifndef GUARDTYPE_H
    #define GUARDTYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <filesystem> // std::filesystem::path
    #include <functional> // std::function
    #include <optional>   // std::optional
    #include <cstdint>    // std::uint8_t, std::uint64_t
    #include <chrono>     // std::chrono::steady_clock, std::chrono::seconds, std::chrono::milliseconds
    #include <string>     // std::string

namespace xnote::guard { // namespace start
//----------------------------------------------------------------//
/* ENUM */

// What started a wipe (never sent to the page: the event `wipe` carries no reason)
enum class Reason: std::uint8_t {
    Panic,      // POST /panic (Esc x3 in the page)
    Heartbeat,  // no beat of the page for the TTL while a sensitive base is unlocked
    Idle,       // no request of the page for N minutes
    Unplug,     // the folder of a sensitive base is gone (USB key out, unmounted)
    Sleep,      // the machine slept or hibernated
    ScreenLock, // the session screen was locked
    Signal,     // SIGINT / SIGTERM / console close while a sensitive base is unlocked
};

// What a trigger does: a wipe (no save, cookie revoked, the app closes) or a polite lock (save, zero, back to the picker)
enum class Action: std::uint8_t {
    Wipe,
    Lock,
};

// What the duress passphrase does (chosen at creation, kept in the sealed header by task 2.B)
enum class DuressAction: std::uint8_t {
    Decoy, // the decoy slot opens a credible decoy base: nothing to destroy
    Wipe,  // the real base is destroyed and a fresh empty base of the same mode opens in its place
};

//----------------------------------------------------------------//
/* STRUCT */

// Every trigger works only while a sensitive base is unlocked (armed); panic works always
struct GuardConfig {
    std::chrono::seconds heartbeatTtl = std::chrono::seconds(20); // POST /heartbeat answers it, the watchdog wipes after it
    std::chrono::seconds idle = std::chrono::minutes(15); // 0 = no idle trigger
    xnote::guard::Action idleAction = xnote::guard::Action::Wipe; // SPEC "Levels": wipe on N minutes idle
    std::chrono::milliseconds sleepJump = std::chrono::milliseconds(5000); // suspended time between two ticks that means a sleep
    std::chrono::milliseconds tick = std::chrono::milliseconds(1000); // pace of the watchdog thread
    std::chrono::milliseconds closeDelay = std::chrono::milliseconds(2000); // after a wipe: the page loads /neutral, then the app closes
    bool unplug = true;
    bool sleep = true;
    bool screenLock = true;
};

// The steps of a wipe and of a lock, given by the core (each one may be empty). A step never sees a secret
struct WipeSteps {
    std::function<void(void)> announce; // SSE `wipe {}` to every stream: the pages go blank first
    std::function<void(void)> zero; // every unlocked sealed or sensitive base zeroed and closed, no final save
    std::function<void(void)> revoke; // every session cookie revoked: later calls are 401 until the next launch
    std::function<void(void)> close; // the process ends (window, RAM profile, core): called closeDelay after the wipe
    std::function<void(const std::string& id)> lock; // the lock path of one base: save, zero, SSE `lock {base}`
};

// Where the triggers read the world: the system by default (xnote::guard::system), fakes in the tests
struct Sources {
    std::function<std::chrono::steady_clock::time_point(void)> now; // monotonic clock
    std::function<std::chrono::nanoseconds(void)> suspended; // time the machine spent asleep since boot (boot clock - monotonic clock)
    std::function<std::optional<bool>(void)> screenLocked; // none = unknown (no session bus, no logind)
    std::function<std::optional<std::uint64_t>(const std::filesystem::path& folder)> device; // id of the device holding the folder, none = gone
};

// One unlocked base the guard watches
struct Watched {
    std::string id;
    std::filesystem::path folder;
    bool sensitive = false; // arms the triggers; a sealed base that is not sensitive is only closed by a wipe
    std::optional<std::uint64_t> device; // device of the folder when it was unlocked
};

} // namespace end
#endif /* GUARDTYPE_H */
