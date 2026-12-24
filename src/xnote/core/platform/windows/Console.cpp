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
##  @file Console.cpp

File Description:
##  Console on Windows: the UTF-8 code page while xnote runs
\**************************************************************/

#include <windows.h> // xstyle: ignore CPP-INCLUDE-ORDER (windows.h before libutils, its _unused macro breaks winioctl.h)
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/core/app/Console.hpp"

xnote::core::ConsoleUtf8::ConsoleUtf8(): _page(GetConsoleOutputCP())
{
    if (this->_page != 0) (void)SetConsoleOutputCP(CP_UTF8);
}

xnote::core::ConsoleUtf8::~ConsoleUtf8()
{
    if (this->_page != 0) (void)SetConsoleOutputCP(this->_page);
}
