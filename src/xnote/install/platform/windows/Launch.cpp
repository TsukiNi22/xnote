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
##  @file Launch.cpp

File Description:
##  Start of the installed binary on Windows: a process outside the Job object of this one
\**************************************************************/

#include <windows.h> // xstyle: ignore CPP-INCLUDE-ORDER (windows.h before libutils, its _unused macro breaks winioctl.h)
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Platform.hpp"
#include <filesystem>
#include <string>

bool xnote::install::spawn_detached(const std::filesystem::path& program)
{
    std::wstring line = L"\"" + program.wstring() + L"\"";
    std::wstring folder = program.parent_path().wstring();
    STARTUPINFOW startup = {};
    PROCESS_INFORMATION info = {};

    startup.cb = sizeof(startup);
    // its own process group, outside the Job object of this process (which kills its children with it)
    BOOL made = CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP | CREATE_BREAKAWAY_FROM_JOB, nullptr, folder.c_str(), &startup, &info);

    if (!made) made = CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP, nullptr, folder.c_str(), &startup, &info);
    if (!made) return false;
    CloseHandle(info.hThread);
    CloseHandle(info.hProcess);
    return true;
}
