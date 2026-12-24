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
##  @file BaseLock.cpp

File Description:
##  Lock of the folder of a base on Linux: flock on <folder>/.lock
\**************************************************************/

#define _Attribute
#define _Exception
#define _Platform
#include <utils/utils.hpp>
#include "xnote/storage/Base.hpp"
#include "xnote/storage/Sql.hpp"
#include <system_error>
#include <filesystem>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
#include <string>

void xnote::storage::Base::lock_(void)
{
    const std::filesystem::path file = this->_folder / ".lock";
    const std::string content = this->lockText_();

    // flock is released by the kernel when the process dies; the inode check skips a file deleted by its last owner
    const std::string name = xnote::storage::sql::utf8(file);
    int fd = -1;

    while (true) {
        struct stat opened = {};
        struct stat current = {};

        fd = ::open(name.c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
        if (fd < 0) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "cannot create the lock file");
        if (::flock(fd, LOCK_EX | LOCK_NB) != 0) _unlikely {
            const int code = errno;

            (void)utils::platform::close(fd);
            if (code == EWOULDBLOCK)
                throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseLocked, xnote::storage::sql::utf8(this->_folder));
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "cannot lock the lock file");
        }
        if (::fstat(fd, &opened) == 0 && ::stat(name.c_str(), &current) == 0 && opened.st_ino == current.st_ino && opened.st_dev == current.st_dev)
            break; // the file at the path is the locked one
        (void)utils::platform::close(fd); // deleted by its owner in between: take the new one
    }
    if (::ftruncate(fd, 0) == 0)
        (void)utils::platform::write(fd, content.data(), content.size());
    this->_lock = fd;
}

void xnote::storage::Base::unlock_(void) noexcept
{
    std::error_code error;

    if (this->_lock < 0) return;
    (void)std::filesystem::remove(this->_folder / ".lock", error); // still locked: nobody takes it before the close
    (void)utils::platform::close(static_cast<int>(this->_lock));
    this->_lock = -1;
}
