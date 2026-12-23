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

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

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
