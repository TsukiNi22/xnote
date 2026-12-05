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
##  @file Targets.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#ifdef _WIN32
    #include <windows.h> // before libutils (its _unused macro breaks winioctl.h)
#else
    #include <sys/statvfs.h>
    #include <unistd.h>
#endif
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Targets.hpp"
#include "xnote/install/Discovery.hpp"
#include <string_view>
#include <filesystem>
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <cstddef>
#include <sstream>
#include <string>
#include <vector>

#define XNOTE_MOUNT_LINES 4096 // lines of mountinfo read at most
#define XNOTE_MOUNT_BYTES (1 << 20) // bytes of mountinfo read at most

namespace fs = std::filesystem;
using utils::exception::ErrorException;
using utils::exception::ExternalCode;

/* ------------------------------- helpers ------------------------------- */

namespace {

bool is_writable(const fs::path& path)
{
    #ifdef _WIN32
        std::error_code error;
        const fs::file_status status = fs::status(path, error);

        return !error && (status.permissions() & fs::perms::owner_write) != fs::perms::none;
    #else
        return ::access(path.c_str(), W_OK) == 0;
    #endif
}

// The folder itself, or its parent when it does not exist yet
bool can_write_at(const fs::path& path)
{
    std::error_code error;

    if (fs::is_directory(path, error)) return is_writable(path);
    if (fs::exists(path, error)) return false;
    return fs::is_directory(path.parent_path(), error) && is_writable(path.parent_path());
}

std::size_t bases_in(const xnote::install::IBaseOpener& opener, const fs::path& folder)
{
    std::error_code error;

    if (!fs::is_directory(folder, error)) return 0;
    try {
        return xnote::install::Discovery(opener, {folder}).scan().size();
    } catch (...) {
        return 0;
    }
}

std::string read_small(const fs::path& path, const std::size_t limit)
{
    std::ifstream file(path, std::ios::binary);
    std::string text(limit, '\0');

    if (!file) return {};
    file.read(text.data(), static_cast<std::streamsize>(limit));
    text.resize(static_cast<std::size_t>(file.gcount()));
    return text;
}

// "\040" style escapes of mountinfo
std::string unescape(const std::string_view text)
{
    std::string out;

    for (std::size_t i = 0; i < text.size(); i++) {
        if (text[i] == '\\' && i + 3 < text.size() && text[i + 1] >= '0' && text[i + 1] <= '3' && text[i + 2] >= '0' && text[i + 2] <= '7' && text[i + 3] >= '0' && text[i + 3] <= '7') {
            out += static_cast<char>(((text[i + 1] - '0') << 6) | ((text[i + 2] - '0') << 3) | (text[i + 3] - '0'));
            i += 3;
        } else out += text[i];
    }
    return out;
}

bool under(const fs::path& path, const fs::path& root)
{
    auto it = path.begin();

    for (auto r = root.begin(); r != root.end(); ++r, ++it) {
        if (it == path.end() || *it != *r) return false;
    }
    return true;
}

void fill_space(const fs::path& path, xnote::install::RemovableDrive& drive)
{
    #ifdef _WIN32
        ULARGE_INTEGER free = {};
        ULARGE_INTEGER total = {};

        if (GetDiskFreeSpaceExW(path.c_str(), &free, &total, nullptr)) {
            drive.freeBytes = free.QuadPart;
            drive.totalBytes = total.QuadPart;
        }
    #else
        struct statvfs info = {};

        if (::statvfs(path.c_str(), &info) == 0) {
            drive.freeBytes = static_cast<std::uint64_t>(info.f_bavail) * info.f_frsize;
            drive.totalBytes = static_cast<std::uint64_t>(info.f_blocks) * info.f_frsize;
        }
    #endif
}

} // namespace

/* ------------------------------- Targets ------------------------------- */

xnote::install::Targets::Targets(const xnote::install::IBaseOpener& opener, xnote::install::TargetsConfig config)
: _opener{opener}, _config{std::move(config)}
{
}

bool xnote::install::Targets::writableAt(const std::filesystem::path& path)
{
    return can_write_at(path);
}

fs::path xnote::install::Targets::normalize(const std::filesystem::path& path)
{
    if (path.empty() || !path.is_absolute()) throw ErrorException(ExternalCode::InstallInvalidTarget, "the folder must be an absolute path");
    for (const fs::path& part: path) {
        if (part == "..") throw ErrorException(ExternalCode::InstallInvalidTarget, "no .. in the path");
    }
    fs::path clean = path.lexically_normal();

    if (!clean.has_filename()) clean = clean.parent_path();
    if (clean.empty() || clean == clean.root_path()) throw ErrorException(ExternalCode::InstallInvalidTarget, "not a root folder");
    return clean;
}

std::string xnote::install::Targets::blockOf(const std::string_view device)
{
    const std::string_view prefix = "/dev/";

    if (device.substr(0, prefix.size()) != prefix) return {};
    std::string name(device.substr(prefix.size()));

    if (name.empty() || name.find('/') != std::string::npos) return {};
    std::size_t end = name.size();

    while (end > 0 && name[end - 1] >= '0' && name[end - 1] <= '9') end--;
    if ((name.rfind("nvme", 0) == 0 || name.rfind("mmcblk", 0) == 0) && end > 0 && end < name.size() && name[end - 1] == 'p') return name.substr(0, end - 1);
    if (name.rfind("nvme", 0) == 0 || name.rfind("mmcblk", 0) == 0) return name; // the whole disk
    return end == 0 ? name : name.substr(0, end);
}

std::vector<xnote::install::MountEntry> xnote::install::Targets::parseMountinfo(const std::string_view text)
{
    std::vector<xnote::install::MountEntry> mounts;
    std::istringstream stream{std::string(text)};
    std::string line;
    std::size_t count = 0;

    while (std::getline(stream, line) && count++ < XNOTE_MOUNT_LINES) {
        std::vector<std::string> fields;
        std::istringstream words(line);
        std::string word;

        while (words >> word)
            fields.push_back(word);
        const auto dash = std::find(fields.begin() + std::min<std::size_t>(6, fields.size()), fields.end(), "-");

        if (fields.size() < 10 || dash == fields.end() || dash + 2 >= fields.end()) continue;
        xnote::install::MountEntry entry;

        entry.path = unescape(fields[4]);
        entry.fs = *(dash + 1);
        entry.device = unescape(*(dash + 2));
        mounts.push_back(std::move(entry));
    }
    return mounts;
}

std::vector<xnote::install::FolderTarget> xnote::install::Targets::folders(void) const
{
    std::vector<xnote::install::FolderTarget> found;
    std::vector<fs::path> paths;
    std::error_code error;

    if (!this->_config.home.empty()) {
        paths.push_back(this->_config.home / "xnote");
        paths.push_back(this->_config.home / "Documents" / "xnote");
    }
    if (!this->_config.data.empty()) paths.push_back(this->_config.data);
    for (const fs::path& path: paths) {
        xnote::install::FolderTarget one;

        one.path = path;
        one.exists = fs::is_directory(path, error);
        one.writable = can_write_at(path);
        one.bases = bases_in(this->_opener, path / "bases");
        found.push_back(std::move(one));
    }
    return found;
}

std::vector<xnote::install::RemovableDrive> xnote::install::Targets::removable(void) const
{
    std::vector<xnote::install::RemovableDrive> drives;

    #ifdef _WIN32
        const DWORD letters = GetLogicalDrives();

        for (int i = 0; i < 26; i++) {
            if ((letters & (1u << i)) == 0) continue;
            const std::wstring root = std::wstring(1, static_cast<wchar_t>(L'A' + i)) + L":\\";

            if (GetDriveTypeW(root.c_str()) != DRIVE_REMOVABLE) continue;
            xnote::install::RemovableDrive drive;
            wchar_t label[MAX_PATH + 1] = {0};

            drive.path = root;
            drive.device = std::string(1, static_cast<char>('A' + i)) + ":";
            if (GetVolumeInformationW(root.c_str(), label, MAX_PATH, nullptr, nullptr, nullptr, nullptr, 0)) drive.label = fs::path(label).string();
            if (drive.label.empty()) drive.label = drive.device;
            fill_space(root, drive);
            drive.writable = can_write_at(root);
            drive.bases = bases_in(this->_opener, fs::path(root) / "xnote" / "bases");
            drives.push_back(std::move(drive));
        }
    #else
        for (const xnote::install::MountEntry& mount: xnote::install::Targets::parseMountinfo(read_small(this->_config.mountinfo, XNOTE_MOUNT_BYTES))) {
            const std::string block = xnote::install::Targets::blockOf(mount.device);
            bool media = false;
            bool flagged = false;

            for (const fs::path& root: this->_config.mediaRoots)
                media = media || (mount.path != root && under(mount.path, root));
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
            fill_space(mount.path, drive);
            drive.writable = can_write_at(mount.path);
            drive.bases = bases_in(this->_opener, mount.path / "xnote" / "bases");
            drives.push_back(std::move(drive));
        }
    #endif
    std::sort(drives.begin(), drives.end(), [](const xnote::install::RemovableDrive& a, const xnote::install::RemovableDrive& b) {return a.label < b.label;});
    return drives;
}

bool xnote::install::Targets::isRemovable(const std::filesystem::path& path) const
{
    for (const xnote::install::RemovableDrive& drive: this->removable()) {
        if (under(path, drive.path)) return true;
    }
    return false;
}

fs::path xnote::install::Targets::defaultFolder(void) const
{
    return this->_config.home.empty() ? this->_config.data : this->_config.home / "xnote";
}

xnote::install::Payload xnote::install::Targets::payload(void) const
{
    xnote::install::Payload found;
    std::vector<fs::path> dirs;
    std::error_code error;

    if (this->_config.program.empty()) return found;
    dirs = {this->_config.program, (this->_config.program / ".." / "lib" / "xnote").lexically_normal(), this->_config.program / "payload"};
    for (const fs::path& dir: dirs) {
        if (found.linuxBinary.empty() && fs::is_regular_file(dir / "xnote", error)) found.linuxBinary = dir / "xnote";
        if (found.windowsBinary.empty() && fs::is_regular_file(dir / "xnote.exe", error)) {
            found.windowsBinary = dir / "xnote.exe";
            if (fs::is_regular_file(dir / "WebView2Loader.dll", error)) found.windowsLoader = dir / "WebView2Loader.dll";
        }
    }
    return found;
}
