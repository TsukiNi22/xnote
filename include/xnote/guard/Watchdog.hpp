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
##  @file Watchdog.hpp

File Description:
##  Deadline of a trigger: fed by the page (heartbeat, activity), expired after its limit while armed
\**************************************************************/

#ifndef WATCHDOG_H
    #define WATCHDOG_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _nodiscard
    #include <chrono>          // std::chrono::steady_clock, std::chrono::milliseconds

namespace xnote::guard { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// No clock inside: every call gets the time, the tests drive it. Not thread safe (the guard holds its lock)
class Watchdog {
    private:
        std::chrono::milliseconds _limit; // 0 = never expires
        std::chrono::steady_clock::time_point _last{};
        bool _armed = false;

    public:
        // ------------ Function ---------- //
        _hot inline void arm(const std::chrono::steady_clock::time_point now)  {this->_armed = true; this->_last = now;}; // arming counts as a feed (the unlock is the first beat)
        _hot inline void disarm(void)                                          {this->_armed = false;};
        _hot inline void feed(const std::chrono::steady_clock::time_point now) {if (now > this->_last) this->_last = now;}; // a late feed never moves the deadline back

        _hot _nodiscard inline bool expired(const std::chrono::steady_clock::time_point now) const {return this->_armed && this->_limit.count() > 0 && now - this->_last >= this->_limit;};

        /* getter */
        _hot _nodiscard inline bool armed(void) const                      {return this->_armed;};
        _hot _nodiscard inline std::chrono::milliseconds limit(void) const {return this->_limit;};

        // ------------ Operator ---------- //
        Watchdog& operator=(const Watchdog& other) = default;
        Watchdog& operator=(Watchdog&& other) = default;

        // ---------- Constructor --------- //
        explicit Watchdog(const std::chrono::milliseconds limit): _limit{limit} { /* Nothing */ };

        Watchdog(const Watchdog& other) = default;
        Watchdog(Watchdog&& other) = default;

        // ----------- Destructor --------- //
        ~Watchdog() = default;
};

} // namespace end
#endif /* WATCHDOG_H */
