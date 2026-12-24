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
##  @file System.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#include <windows.h> // xstyle: ignore CPP-INCLUDE-ORDER (before libutils, its _unused macro breaks winioctl.h)
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/guard/System.hpp"
#include <filesystem>
#include <optional>
#include <cstdint>
#include <chrono>
#include <string>

/* ------------------------------- system -------------------------------- */

std::chrono::nanoseconds xnote::guard::system::suspended(void) noexcept
{
    ULONGLONG unbiased = 0; // 100 ns units, without the time asleep
    const ULONGLONG ticks = GetTickCount64(); // ms, with the time asleep (read second: the gap can only look smaller)

    if (!QueryUnbiasedInterruptTime(&unbiased)) return std::chrono::nanoseconds(0);
    const std::chrono::nanoseconds awake = std::chrono::nanoseconds(static_cast<std::int64_t>(unbiased) * 100);
    const std::chrono::nanoseconds total = std::chrono::milliseconds(static_cast<std::int64_t>(ticks));

    return total > awake ? total - awake : std::chrono::nanoseconds(0);
}

std::optional<bool> xnote::guard::system::screenLocked(void) noexcept
{
    // A locked workstation moves the input to the Winlogon desktop: this process cannot open it, or it is not "Default".
    // Polled like logind on Linux: no hidden window, no message loop for WTSRegisterSessionNotification
    HDESK desktop = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
    wchar_t name[64] = {};
    DWORD size = 0;
    bool locked = true;

    if (desktop == nullptr) return GetLastError() == ERROR_ACCESS_DENIED ? std::optional<bool>(true) : std::nullopt;
    if (GetUserObjectInformationW(desktop, UOI_NAME, name, sizeof(name) - sizeof(wchar_t), &size))
        locked = std::wstring(name) != L"Default";
    else
        locked = false;
    CloseDesktop(desktop);
    return locked;
}

std::optional<std::uint64_t> xnote::guard::system::device(const std::filesystem::path& folder) noexcept
{
    wchar_t root[MAX_PATH] = {};
    DWORD serial = 0;
    const DWORD attributes = GetFileAttributesW(folder.c_str());

    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) return std::nullopt;
    if (!GetVolumePathNameW(folder.c_str(), root, MAX_PATH)) return std::nullopt;
    if (!GetVolumeInformationW(root, nullptr, 0, &serial, nullptr, nullptr, nullptr, 0)) return std::uint64_t(0); // the folder is there, its volume says nothing
    return static_cast<std::uint64_t>(serial);
}
