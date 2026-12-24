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
##  @file Drives.cpp

File Description:
##  Removable volumes on Windows: the drive letters of type DRIVE_REMOVABLE
\**************************************************************/

#include <windows.h> // xstyle: ignore CPP-INCLUDE-ORDER (windows.h before libutils, its _unused macro breaks winioctl.h)
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Platform.hpp"
#include <filesystem>
#include <string>
#include <vector>

std::vector<xnote::install::RemovableDrive> xnote::install::Targets::mounted_(void) const
{
    std::vector<xnote::install::RemovableDrive> drives;

    const DWORD letters = GetLogicalDrives();

    for (int i = 0; i < 26; i++) {
        if ((letters & (1u << i)) == 0) continue;
        const std::wstring root = std::wstring(1, static_cast<wchar_t>(L'A' + i)) + L":\\";

        if (GetDriveTypeW(root.c_str()) != DRIVE_REMOVABLE) continue;
        xnote::install::RemovableDrive drive;
        wchar_t label[MAX_PATH + 1] = {0};

        drive.path = root;
        drive.device = std::string(1, static_cast<char>('A' + i)) + ":";
        if (GetVolumeInformationW(root.c_str(), label, MAX_PATH, nullptr, nullptr, nullptr, nullptr, 0)) drive.label = std::filesystem::path(label).string();
        if (drive.label.empty()) drive.label = drive.device;
        drives.push_back(std::move(drive));
    }
    return drives;
}
