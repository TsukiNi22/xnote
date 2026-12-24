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
##  Stop signals on Linux: an atomic flag set by the handlers
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/core/app/Signals.hpp"
#include <csignal>

// The handlers only set the flag (nothing else is allowed in a signal handler)
static void signal_handler(int)
{
    xnote::core::stop_flag.store(true);
}

void xnote::core::install_stop_signals(void)
{
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);
    std::signal(SIGPIPE, SIG_IGN);
    if (std::signal(SIGHUP, signal_handler) == SIG_IGN) std::signal(SIGHUP, SIG_IGN); // the terminal closed: stop and wipe, unless ignored (nohup)
}

void xnote::core::restore_stop_signals(void) noexcept
{
    std::signal(SIGINT, SIG_DFL);
    std::signal(SIGTERM, SIG_DFL);
    if (std::signal(SIGHUP, SIG_DFL) == SIG_IGN) std::signal(SIGHUP, SIG_IGN);
}

void xnote::core::watch_console_close(std::function<void(void)> closing) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    (void)closing; // a closed terminal sends SIGHUP
}
