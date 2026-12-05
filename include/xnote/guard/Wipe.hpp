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
##  @file Wipe.hpp

File Description:
##  Wipe orchestration: one entry point, run once, in a fixed order, from any thread
\**************************************************************/

#ifndef WIPE_H
    #define WIPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include "GuardType.hpp"   // xnote::guard::WipeSteps, Reason
    #include <functional>      // std::function
    #include <optional>        // std::optional
    #include <cstddef>         // std::size_t
    #include <atomic>          // std::atomic
    #include <string>          // std::string
    #include <mutex>           // std::mutex

namespace xnote::guard { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// The order of a wipe is fixed: 1. announce (SSE `wipe`: the pages go blank before anything else), 2. zero (every unlocked
// sealed or sensitive base, no final save), 3. revoke (the session cookies: 401 from now on), 4. close (the process).
// A step that throws is skipped, the next ones still run. The first run is the only one: later calls wait for its end, then
// return false (idempotent, thread safe). A lock after a wipe does nothing; a lock never holds a wipe back.
class Wipe {
    private:
        xnote::guard::WipeSteps _steps;
        mutable std::mutex _run; // held during a whole run: a second caller returns once the wipe is complete
        std::atomic<bool> _done = false;
        std::optional<xnote::guard::Reason> _reason;
        std::atomic<std::size_t> _failures = 0; // steps that threw (wipe and locks)

        // ---------- Pre-Function -------- //
        _cold bool step_(const std::function<void(void)>& step) noexcept; // false when the step threw

    public:
        // ---------- Pre-Function -------- //
        _cold bool run(const xnote::guard::Reason reason) noexcept; // true for the call that wiped, false once already wiped
        _cold void lock(const std::string& id) noexcept; // the lock path of one base, unless wiped (never waits for a running wipe)
        _cold _nodiscard std::optional<xnote::guard::Reason> reason(void) const; // what started the wipe, none before

        // ------------ Function ---------- //
        /* getter */
        _hot _nodiscard inline bool done(void) const noexcept             {return this->_done.load();};
        _cold _nodiscard inline std::size_t failures(void) const noexcept {return this->_failures.load();};

        // ------------ Operator ---------- //
        Wipe& operator=(const Wipe& other) = delete;
        Wipe& operator=(Wipe&& other) = delete;

        // ---------- Constructor --------- //
        explicit Wipe(xnote::guard::WipeSteps steps);

        Wipe(const Wipe& other) = delete;
        Wipe(Wipe&& other) = delete;

        // ----------- Destructor --------- //
        ~Wipe() = default;
};

} // namespace end
#endif /* WIPE_H */
