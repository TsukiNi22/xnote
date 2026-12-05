/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file Panic.cpp

File Description:
##  The panic key (Esc pressed 3 times within 1.2 s) and the sequence that erases the terminal
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/Panic.hpp"
#include <algorithm>

bool xnote::tty::PanicKeys::press(const std::chrono::steady_clock::time_point now)
{
    std::erase_if(this->_presses, [now](const std::chrono::steady_clock::time_point& at) {return now - at >= xnote::tty::PanicKeys::WINDOW;});
    this->_presses.push_back(now);
    if (this->_presses.size() < xnote::tty::PanicKeys::PRESSES) return false;
    this->_presses.clear();
    return true;
}

void xnote::tty::PanicKeys::reset(void)
{
    this->_presses.clear();
}

std::string_view xnote::tty::panic_sequence(void)
{
    return "\x1b[?1000l\x1b[?1006l\x1b[?2004l\x1b[?1049l\x1b[0m\x1b[2J\x1b[3J\x1b[H\x1b[?25h\x1b" "c";
}
