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
##  @file ScreenLock.hpp

File Description:
##  Screen lock: the passage of the session from unlocked to locked
\**************************************************************/

#ifndef SCREENLOCK_H
    #define SCREENLOCK_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _nodiscard
    #include <optional>        // std::optional

namespace xnote::guard { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Fires on the edge only (unlocked then locked): a lock hint stuck at true, or a screen already locked when a base is
// unlocked from elsewhere, never wipes in a loop. An unknown state (no logind, no input desktop) keeps the last one.
// Not thread safe (the guard holds its lock)
class ScreenLock {
    private:
        std::optional<bool> _last; // none = never known since the reset

    public:
        // ------------ Function ---------- //
        _hot inline void reset(void) {this->_last.reset();}; // on arm: the first known state is the base line

        _hot _nodiscard inline bool check(const std::optional<bool> locked) // true = the screen was just locked
        {
            const std::optional<bool> last = this->_last;

            if (!locked.has_value()) return false;
            this->_last = locked;
            return *locked && last.has_value() && !*last;
        };

        // ------------ Operator ---------- //
        ScreenLock& operator=(const ScreenLock& other) = default;
        ScreenLock& operator=(ScreenLock&& other) = default;

        // ---------- Constructor --------- //
        ScreenLock() = default;

        ScreenLock(const ScreenLock& other) = default;
        ScreenLock(ScreenLock&& other) = default;

        // ----------- Destructor --------- //
        ~ScreenLock() = default;
};

} // namespace end
#endif /* SCREENLOCK_H */
