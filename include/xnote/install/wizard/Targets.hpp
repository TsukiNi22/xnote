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
##  @file Targets.hpp
File Description:
##  Where the wizard can write: folders, removable drives, and the binaries it copies
\**************************************************************/
#ifndef TARGETS_H
    #define TARGETS_H
    //----------------------------------------------------------------//
    /* INCLUDE */
    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _cold, _nodiscard
    #include "../IBaseOpener.hpp"           // xnote::install::IBaseOpener
    #include <string_view>                  // std::string_view
    #include <filesystem>                   // std::filesystem::path
    #include <functional>                   // std::function
    #include <cstdint>                      // std::uint64_t
    #include <string>                       // std::string
    #include <vector>                       // std::vector
namespace xnote::install { // namespace start
//----------------------------------------------------------------//
/* STRUCT */
// A folder the wizard proposes (GET /install/targets "folders")
struct FolderTarget {
    std::filesystem::path path;
    std::size_t bases = 0;           // bases found in <path>/bases
    bool exists = false;
    bool writable = false;           // the folder, or its parent when it does not exist yet
};
// A removable drive (GET /install/targets "removable")
struct RemovableDrive {
    std::string label;
    std::string device;              // /dev/sdb1, or the drive letter on Windows
    std::filesystem::path path;      // mount point
    std::string fs;
    std::uint64_t freeBytes = 0;
    std::uint64_t totalBytes = 0;
    bool writable = false;
    std::size_t bases = 0;           // bases found in <path>/xnote/bases
};
// One line of /proc/self/mountinfo
struct MountEntry {
    std::string device;
    std::filesystem::path path;      // mount point, octal escapes decoded
    std::string fs;
};
// The binaries the wizard copies; empty = not in this package
struct Payload {
    std::filesystem::path linuxBinary;
    std::filesystem::path windowsBinary;
    std::filesystem::path windowsLoader; // WebView2Loader.dll beside the Windows binary (the window of Windows loads it from the folder of xnote.exe); empty = not shipped
};
// Where it all lives (the tests give their own folders and fixture files)
struct TargetsConfig {
    std::filesystem::path program;                          // real folder of the running binary
    std::filesystem::path home;                             // the user's home folder
    std::filesystem::path data;                             // user data folder of the app
    std::filesystem::path mountinfo = "/proc/self/mountinfo";
    std::filesystem::path sysBlock = "/sys/block";
    std::vector<std::filesystem::path> mediaRoots;          // udisks mount roots: /run/media/$USER, /media/$USER
    std::string self;                                       // name of the running binary: xnote or xnote.exe
};
//----------------------------------------------------------------//
/* CLASS */
class Targets {
    private:
        const xnote::install::IBaseOpener& _opener;
        xnote::install::TargetsConfig _config;

        // ---------- Pre-Function -------- //
        _cold _nodiscard std::vector<xnote::install::RemovableDrive> mounted_(void) const; // the removable volumes (path, device, fs, label): install/platform/<os>/Drives.cpp
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard std::vector<xnote::install::FolderTarget> folders(void) const; // ~/xnote, ~/Documents/xnote, the user data folder
        _cold _nodiscard std::vector<xnote::install::RemovableDrive> removable(void) const; // Linux: mountinfo + /sys/block/*/removable + media roots; Windows: GetDriveTypeW
        _cold _nodiscard xnote::install::Payload payload(void) const; // the running binary and the other one: <program>, <program>/../lib/xnote, <program>/payload
        _cold _nodiscard bool isRemovable(const std::filesystem::path& path) const; // the path is on a drive of removable()
        _cold _nodiscard static bool writableAt(const std::filesystem::path& path); // the folder is writable, or does not exist yet and its parent is
        _cold _nodiscard static std::filesystem::path normalize(const std::filesystem::path& path); // InstallInvalidTarget: relative, "..", empty, a root
        _cold _nodiscard static std::vector<xnote::install::MountEntry> parseMountinfo(const std::string_view text); // malformed lines skipped, at most 4096 lines
        _cold _nodiscard static std::string blockOf(const std::string_view device); // /dev/sdb1 -> sdb, /dev/nvme0n1p2 -> nvme0n1, /dev/mmcblk0p1 -> mmcblk0, "" when not a /dev one
        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline const xnote::install::TargetsConfig& config(void) const {return this->_config;};
        _cold _nodiscard inline std::filesystem::path defaultFolder(void) const         {return this->_config.home.empty() ? this->_config.data : this->_config.home / "xnote";}; // ~/xnote
        // ------------ Operator ---------- //
        Targets& operator=(const Targets& other) = delete;
        Targets& operator=(Targets&& other) = delete;
        // ---------- Constructor --------- //
        Targets(const xnote::install::IBaseOpener& opener, xnote::install::TargetsConfig config);
        Targets(const Targets& other) = delete;
        Targets(Targets&& other) = delete;
        // ----------- Destructor --------- //
        ~Targets() = default;
};
} // namespace end
#endif /* TARGETS_H */
