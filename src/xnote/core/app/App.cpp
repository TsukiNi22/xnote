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
##  @file App.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#include "xnote/crypto/Hardening.hpp"
#include "xnote/core/Licenses.hpp"
#include "xnote/core/app/App.hpp"
#include <iostream>

#ifndef XNOTE_VERSION
    #error "XNOTE_VERSION is defined by the CMakeLists.txt (project version)"
#endif

void xnote::core::App::run(void)
{
    // Informations only: printed, then exit
    if (this->_options.version) {std::cout << "xnote v" << XNOTE_VERSION << std::endl; return;}
    if (this->_options.licenses) {xnote::core::print_licenses(std::cout); return;}
    if (!this->_options.completion.empty()) {std::cout << this->_options.completion; return;}

    // Before any secret can exist: no core dump, no error report, a higher lock limit. Every role, not only once a sensitive
    // base is chosen: the picker can open one at any time, and a dump during its unlock would already be too late
    (void)xnote::crypto::hardening::hardenProcess();

    // Role picked by init: runLocal_ decides the window, the terminal or the address from it
    this->runLocal_();
}
