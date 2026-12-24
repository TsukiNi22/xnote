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
##  @file SealedFileIo.cpp

File Description:
##  System calls of one file of a sealed base on Linux
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/File.hpp"
#include <system_error>
#include <filesystem>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <string>
#include <cerrno>

std::string xnote::storage::sealed::File::reason_(void) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return std::generic_category().message(errno);
}

void xnote::storage::sealed::File::open_(const xnote::storage::sealed::Access access)
{
    int flags = O_CLOEXEC | O_NOFOLLOW;
    int fd = -1;

    switch (access) {
        case xnote::storage::sealed::Access::Read:   flags |= O_RDONLY; break;
        case xnote::storage::sealed::Access::Update: flags |= O_RDWR; break;
        case xnote::storage::sealed::Access::Create: flags |= O_RDWR | O_CREAT | O_TRUNC; break;
    }
    do {
        fd = ::open(this->_path.c_str(), flags, 0600);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0) _unlikely {
        if (errno == ENOENT)
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseNotFound, this->_path.filename().string());
        this->fail_(this->_path, "cannot open");
    }
    this->_handle = fd;
    if (access == xnote::storage::sealed::Access::Create) (void)::fchmod(fd, 0600); // an older file kept its mode
}

void xnote::storage::sealed::File::close(void) noexcept
{
    if (this->_handle < 0) return;
    (void)::close(static_cast<int>(this->_handle));
    this->_handle = -1;
}

std::size_t xnote::storage::sealed::File::readSome_(const std::uint64_t offset, const std::span<std::uint8_t> out)
{
    ssize_t got = 0;

    do {
        got = ::pread(static_cast<int>(this->_handle), out.data(), out.size(), static_cast<off_t>(offset));
    } while (got < 0 && errno == EINTR);
    if (got < 0) _unlikely
        this->fail_(this->_path, "cannot read");
    return static_cast<std::size_t>(got);
}

std::size_t xnote::storage::sealed::File::writeSome_(const std::uint64_t offset, const std::span<const std::uint8_t> bytes)
{
    ssize_t put = 0;

    do {
        put = ::pwrite(static_cast<int>(this->_handle), bytes.data(), bytes.size(), static_cast<off_t>(offset));
    } while (put < 0 && errno == EINTR);
    if (put <= 0) _unlikely
        this->fail_(this->_path, "cannot write");
    return static_cast<std::size_t>(put);
}

void xnote::storage::sealed::File::sync(void)
{
    int rc = 0;

    do {
        rc = ::fsync(static_cast<int>(this->_handle));
    } while (rc != 0 && errno == EINTR);
    if (rc != 0) _unlikely
        this->fail_(this->_path, "cannot flush");
}

std::uint64_t xnote::storage::sealed::File::size(void) const
{
    struct stat info = {};

    if (::fstat(static_cast<int>(this->_handle), &info) != 0) _unlikely
        this->fail_(this->_path, "cannot stat");
    return static_cast<std::uint64_t>(info.st_size);
}

void xnote::storage::sealed::File::replace(const std::filesystem::path& from, const std::filesystem::path& to)
{
    if (::rename(from.c_str(), to.c_str()) != 0) _unlikely
        File::fail_(to, "cannot replace");
}

void xnote::storage::sealed::File::syncFolder(const std::filesystem::path& folder) noexcept
{
    const int fd = ::open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);

    if (fd < 0) return;
    (void)::fsync(fd);
    (void)::close(fd);
}
