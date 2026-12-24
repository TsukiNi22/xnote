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
##  Removable volumes on Linux: mountinfo, /sys/block/<disk>/removable and the media roots
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Platform.hpp"
#include <filesystem>
#include <cstddef>
#include <fstream>
#include <string>
#include <vector>

#define XNOTE_MOUNT_BYTES (1 << 20) // bytes of mountinfo read at most

namespace {

std::string read_small(const std::filesystem::path& path, const std::size_t limit)
{
    std::ifstream file(path, std::ios::binary);
    std::string text(limit, '\0');

    if (!file) return {};
    file.read(text.data(), static_cast<std::streamsize>(limit));
    text.resize(static_cast<std::size_t>(file.gcount()));
    return text;
}

} // namespace

std::vector<xnote::install::RemovableDrive> xnote::install::Targets::mounted_(void) const
{
    std::vector<xnote::install::RemovableDrive> drives;

    for (const xnote::install::MountEntry& mount: xnote::install::Targets::parseMountinfo(read_small(this->_config.mountinfo, XNOTE_MOUNT_BYTES))) {
        const std::string block = xnote::install::Targets::blockOf(mount.device);
        bool media = false;
        bool flagged = false;

        for (const std::filesystem::path& root: this->_config.mediaRoots)
            media = media || (mount.path != root && xnote::install::is_under(mount.path, root));
        if (!block.empty()) {
            const std::string flag = read_small(this->_config.sysBlock / block / "removable", 8);

            flagged = !flag.empty() && flag[0] == '1';
        }
        if (!media && !flagged) continue;
        xnote::install::RemovableDrive drive;

        drive.device = mount.device;
        drive.path = mount.path;
        drive.fs = mount.fs;
        drive.label = mount.path.filename().string();
        if (drive.label.empty()) drive.label = mount.device;
        drives.push_back(std::move(drive));
    }
    return drives;
}
