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

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Platform.hpp"
#include "xnote/install/wizard/Targets.hpp"
#include "xnote/install/Discovery.hpp"
#include <string_view>
#include <filesystem>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <sstream>
#include <string>
#include <vector>

#define XNOTE_MOUNT_LINES 4096 // lines of mountinfo read at most

namespace fs = std::filesystem;
using utils::exception::ErrorException;
using utils::exception::ExternalCode;

bool xnote::install::is_under(const fs::path& path, const fs::path& root)
{
    auto it = path.begin();

    for (auto r = root.begin(); r != root.end(); ++r, ++it) {
        if (it == path.end() || *it != *r) return false;
    }
    return true;
}

/* ------------------------------- helpers ------------------------------- */

namespace {

// The folder itself, or its parent when it does not exist yet
bool can_write_at(const fs::path& path)
{
    std::error_code error;

    if (fs::is_directory(path, error)) return xnote::install::is_writable(path);
    if (fs::exists(path, error)) return false;
    return fs::is_directory(path.parent_path(), error) && xnote::install::is_writable(path.parent_path());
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

} // namespace

/* ------------------------------- Targets ------------------------------- */

xnote::install::Targets::Targets(const xnote::install::IBaseOpener& opener, xnote::install::TargetsConfig config)
: _opener{opener}, _config{std::move(config)}
{
}

bool xnote::install::Targets::writableAt(const std::filesystem::path& path) // xstyle: ignore CPP-SINGLE-STATEMENT (uses a file-local helper)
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
    std::vector<xnote::install::RemovableDrive> drives = this->mounted_();

    for (xnote::install::RemovableDrive& drive: drives) {
        xnote::install::fill_space(drive.path, drive);
        drive.writable = can_write_at(drive.path);
        drive.bases = bases_in(this->_opener, drive.path / "xnote" / "bases");
    }
    std::sort(drives.begin(), drives.end(), [](const xnote::install::RemovableDrive& a, const xnote::install::RemovableDrive& b) {return a.label < b.label;});
    return drives;
}

bool xnote::install::Targets::isRemovable(const std::filesystem::path& path) const
{
    for (const xnote::install::RemovableDrive& drive: this->removable()) {
        if (xnote::install::is_under(path, drive.path)) return true;
    }
    return false;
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
