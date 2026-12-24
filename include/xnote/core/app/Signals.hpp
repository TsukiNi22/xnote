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
##  @file Signals.hpp

File Description:
##  Stop signals of the process: SIGINT and SIGTERM (Linux), Ctrl+C, Ctrl+Break and console close (Windows)
\**************************************************************/

#ifndef SIGNALS_H
    #define SIGNALS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <functional>      // std::function
    #include <atomic>          // std::atomic

namespace xnote::core { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// The handlers only set an atomic flag (safe in a signal handler): the run loop reads it with stop_signalled()
// Linux also ignores SIGPIPE: a closed socket gives an error on write, never a kill
inline std::atomic<bool> stop_flag = false; // lock free: allowed in a signal handler
_cold void install_stop_signals(void);
_cold void restore_stop_signals(void) noexcept; // default behaviour back: a second Ctrl+C during the shutdown kills at once
_cold void watch_console_close(std::function<void(void)> closing); // Windows: console closed, logoff, shutdown (empty: removed); nothing on Linux
_cold _nodiscard inline bool stop_signalled(void) noexcept {return xnote::core::stop_flag.load();};
_cold inline void clear_stop_signal(void) noexcept         {xnote::core::stop_flag.store(false);};

} // namespace end
#endif /* SIGNALS_H */
