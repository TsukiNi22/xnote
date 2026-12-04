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
##  @file OpenUrl.cpp

File Description:
##  Open an address with ShellExecuteW (Windows)
\**************************************************************/

#ifdef _WIN32
    #include <windows.h> // before libutils (its _unused macro breaks winioctl.h)

    #include <shellapi.h> // ShellExecuteW, needs windows.h first
#endif
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/window/OpenUrl.hpp"
#include <string>

void xnote::window::open_url(const std::string& url)
{
    if (!xnote::window::valid_url(url)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowInvalidUrl, "the address is not an http(s) one");

    // valid_url keeps ASCII only: the wide string is the same characters
    const std::wstring address(url.begin(), url.end());
    const INT_PTR result = reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", address.c_str(), nullptr, nullptr, SW_SHOWNORMAL));

    if (result <= 32) _unlikely // 32 or less: an error code
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowOpenFailed, "ShellExecuteW code " + std::to_string(result));
}
