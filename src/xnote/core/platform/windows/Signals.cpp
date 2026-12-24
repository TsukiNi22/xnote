/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Signals.cpp

File Description:
##  Stop signals on Windows: an atomic flag set by the handlers and the console events
\**************************************************************/

#include <windows.h> // xstyle: ignore CPP-INCLUDE-ORDER (windows.h before libutils, its _unused macro breaks winioctl.h)
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/core/app/Signals.hpp"
#include "xnote/window/Win32.hpp" // xnote::window::on_console_close
#include <iostream>
#include <utility>
#include <csignal>

// The handlers only set the flag (nothing else is allowed in a signal handler)
static void signal_handler(int)
{
    xnote::core::stop_flag.store(true);
}

// Ctrl+C, Ctrl+Break, console close, logoff and shutdown: the run loop stops by itself
static BOOL WINAPI console_handler(DWORD event)
{
    xnote::core::stop_flag.store(true);
    if (event == CTRL_CLOSE_EVENT || event == CTRL_LOGOFF_EVENT || event == CTRL_SHUTDOWN_EVENT) Sleep(4000); // Windows ends the process when the handler returns: leave time to stop
    return TRUE;
}

void xnote::core::install_stop_signals(void)
{
    // The C signals too: raise(SIGTERM) from the code (and the tests) reaches the flag on every system
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);
    if (!SetConsoleCtrlHandler(console_handler, TRUE)) _unlikely
        std::cerr << "The console events (close, logoff) will not stop xnote cleanly: the handler was refused\n";
}

void xnote::core::restore_stop_signals(void) noexcept
{
    std::signal(SIGINT, SIG_DFL);
    std::signal(SIGTERM, SIG_DFL);
    (void)SetConsoleCtrlHandler(console_handler, FALSE); // nothing to do when it fails: the process is ending
}

void xnote::core::watch_console_close(std::function<void(void)> closing) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    (void)xnote::window::on_console_close(std::move(closing));
}
