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
##  @file SleepJump.hpp

File Description:
##  Sleep and hibernation: a jump of the time the machine spent suspended between two checks
\**************************************************************/

#ifndef SLEEPJUMP_H
    #define SLEEPJUMP_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _nodiscard
    #include <optional>        // std::optional
    #include <chrono>          // std::chrono::nanoseconds, std::chrono::milliseconds

namespace xnote::guard { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// The monotonic clock stops while the machine sleeps, the boot clock does not (Linux CLOCK_MONOTONIC / CLOCK_BOOTTIME,
// Windows QueryUnbiasedInterruptTime / GetTickCount64): their gap is the time spent asleep. A growth of the gap over the
// threshold between two checks is a sleep. Not thread safe (the guard holds its lock)
class SleepJump {
    private:
        std::chrono::milliseconds _threshold;
        std::optional<std::chrono::nanoseconds> _last; // gap at the previous check, none = not started

    public:
        // ------------ Function ---------- //
        _hot inline void reset(void) {this->_last.reset();}; // the next check is a new start (on arm)

        _hot _nodiscard inline bool check(const std::chrono::nanoseconds suspended) // true = the machine slept since the previous check
        {
            const std::optional<std::chrono::nanoseconds> last = this->_last;

            this->_last = suspended;
            return last.has_value() && suspended - *last >= this->_threshold;
        };

        // ------------ Operator ---------- //
        SleepJump& operator=(const SleepJump& other) = default;
        SleepJump& operator=(SleepJump&& other) = default;

        // ---------- Constructor --------- //
        explicit SleepJump(const std::chrono::milliseconds threshold): _threshold{threshold} { /* Nothing */ };

        SleepJump(const SleepJump& other) = default;
        SleepJump(SleepJump&& other) = default;

        // ----------- Destructor --------- //
        ~SleepJump() = default;
};

} // namespace end
#endif /* SLEEPJUMP_H */
