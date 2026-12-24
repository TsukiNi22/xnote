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
##  @file Signals.cpp

File Description:
##  Stop signals: an atomic flag set by the handlers
\**************************************************************/

#ifdef _WIN32
    #include <windows.h>
#endif
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/core/app/Signals.hpp"
#include <iostream>
#include <csignal>

// The handlers only set the flag (nothing else is allowed in a signal handler)
static void signal_handler(int)
{
    xnote::core::stop_flag.store(true);
}

#ifdef _WIN32
    // Ctrl+C, Ctrl+Break, console close, logoff and shutdown: the run loop stops by itself
    static BOOL WINAPI console_handler(DWORD event)
    {
        xnote::core::stop_flag.store(true);
        if (event == CTRL_CLOSE_EVENT || event == CTRL_LOGOFF_EVENT || event == CTRL_SHUTDOWN_EVENT) Sleep(4000); // Windows ends the process when the handler returns: leave time to stop
        return TRUE;
    }
#endif

void xnote::core::install_stop_signals(void)
{
    // The C signals too: raise(SIGTERM) from the code (and the tests) reaches the flag on every system
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);
    #ifdef _WIN32
        const BOOL installed = SetConsoleCtrlHandler(console_handler, TRUE);

        if (!installed) _unlikely
            std::cerr << "The console events (close, logoff) will not stop xnote cleanly: the handler was refused\n";
    #else
        std::signal(SIGPIPE, SIG_IGN);
        if (std::signal(SIGHUP, signal_handler) == SIG_IGN) std::signal(SIGHUP, SIG_IGN); // the terminal closed: stop and wipe, unless ignored (nohup)
    #endif
}

void xnote::core::restore_stop_signals(void) noexcept
{
    std::signal(SIGINT, SIG_DFL);
    std::signal(SIGTERM, SIG_DFL);
    #ifndef _WIN32
        if (std::signal(SIGHUP, SIG_DFL) == SIG_IGN) std::signal(SIGHUP, SIG_IGN);
    #endif
    #ifdef _WIN32
        const BOOL removed = SetConsoleCtrlHandler(console_handler, FALSE);

        (void)removed; // nothing to do when it fails: the process is ending
    #endif
}
