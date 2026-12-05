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
##  @file ChildProcess.cpp

File Description:
##  Child process tied to the core (Windows (task 3.B))
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/ChildProcess.hpp"
#include <string>
#include <vector>

void xnote::window::ChildProcess::start(const std::vector<std::string>& argv)
{
    /* Phase 2 */
    (void)argv;
}

void xnote::window::ChildProcess::wait(void) noexcept
{
    /* Phase 2 */
}

void xnote::window::ChildProcess::terminate(void) noexcept
{
    /* Phase 2 */
}

bool xnote::window::ChildProcess::running(void) const noexcept
{
    return false;
}
