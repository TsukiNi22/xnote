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
##  @file HandoffLock.cpp

File Description:
##  Handoff of the second launch on Linux: the private folder, the lock, the owner of a file
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/core/app/Handoff.hpp"
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstdlib>
#include <cerrno>
#include <string>

std::filesystem::path xnote::core::Handoff::runtimeFolder(void)
{
    const char* runtime = std::getenv("XDG_RUNTIME_DIR");

    if (runtime != nullptr && runtime[0] == '/') return std::filesystem::path(runtime) / "xnote";
    return std::filesystem::path("/tmp") / ("xnote-" + xnote::core::user_tag());
}

bool xnote::core::private_folder(const std::filesystem::path& folder)
{
    struct stat info{};

    // A folder made by someone else, a link or one open to the others is never used (the same name in /tmp could be planted)
    (void)::mkdir(folder.c_str(), 0700);
    if (::lstat(folder.c_str(), &info) != 0) return false;
    if (!S_ISDIR(info.st_mode) || info.st_uid != ::geteuid()) return false;
    if ((info.st_mode & 077) != 0) return ::chmod(folder.c_str(), 0700) == 0;
    return true;
}

int xnote::core::lock_file(const std::filesystem::path& path, std::intptr_t& handle)
{
    const int fd = ::open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);

    if (fd < 0) return -1;
    if (::flock(fd, LOCK_EX | LOCK_NB) == 0) {
        handle = fd;
        return 0;
    }
    const int why = errno;

    (void)::close(fd);
    return why == EWOULDBLOCK ? 1 : -1;
}

void xnote::core::unlock_file(const std::intptr_t handle) noexcept // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    if (handle >= 0) (void)::close(static_cast<int>(handle)); // closing frees the flock; the file stays (an unlink would race a new owner)
}

bool xnote::core::private_file(const std::filesystem::path& path)
{
    struct stat info{};

    if (::lstat(path.c_str(), &info) != 0) return false;
    return S_ISREG(info.st_mode) && info.st_uid == ::geteuid() && (info.st_mode & 077) == 0;
}

void xnote::core::restrict_file(const std::filesystem::path& path) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    (void)::chmod(path.c_str(), 0600);
}

std::string xnote::core::user_tag(void) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return std::to_string(static_cast<long>(::geteuid()));
}
