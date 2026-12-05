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
##  @file File.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#ifdef _WIN32
    #include <windows.h> // before libutils (its _unused macro breaks winioctl.h)
#endif
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/File.hpp"
#include <system_error>
#include <filesystem>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <string>
#include <span>
#ifndef _WIN32
    #include <sys/stat.h>
    #include <unistd.h>
    #include <fcntl.h>
    #include <cerrno>
#endif

namespace {

constexpr std::size_t IO_STEP = 1 << 30; // largest read or write of one call
#ifdef _WIN32
    constexpr DWORD REPLACE_TRIES = 10; // MoveFileExW refused by a reader of the target: 1.1 s of waits at most
    constexpr DWORD REPLACE_WAIT_MS = 25; // wait before the try n + 1: n times this
#endif

// StorageIo with the file name and the system message
[[noreturn]] void fail(const std::filesystem::path& path, const std::string& what)
{
    #ifdef _WIN32
        const std::string reason = std::system_category().message(static_cast<int>(GetLastError()));
    #else
        const std::string reason = std::generic_category().message(errno);
    #endif

    throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, what + " " + path.filename().string() + ": " + reason);
}

}

xnote::storage::sealed::File::File(const std::filesystem::path& path, const xnote::storage::sealed::Access access)
: _path{path}
{
    #ifdef _WIN32
        DWORD rights = GENERIC_READ;
        DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
        DWORD disposition = OPEN_EXISTING;
        HANDLE handle = INVALID_HANDLE_VALUE;

        if (access != xnote::storage::sealed::Access::Read) rights |= GENERIC_WRITE;
        if (access == xnote::storage::sealed::Access::Create) {
            share = FILE_SHARE_READ | FILE_SHARE_DELETE; // nobody writes the new file beside us
            disposition = CREATE_ALWAYS;
        }
        handle = CreateFileW(path.wstring().c_str(), rights, share, nullptr, disposition, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE) _unlikely {
            const DWORD code = GetLastError();

            if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND)
                throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseNotFound, path.filename().string());
            fail(path, "cannot open");
        }
        this->_handle = handle;
    #else
        int flags = O_CLOEXEC | O_NOFOLLOW;

        switch (access) {
            case xnote::storage::sealed::Access::Read:   flags |= O_RDONLY; break;
            case xnote::storage::sealed::Access::Update: flags |= O_RDWR; break;
            case xnote::storage::sealed::Access::Create: flags |= O_RDWR | O_CREAT | O_TRUNC; break;
        }
        do {
            this->_fd = ::open(path.c_str(), flags, 0600);
        } while (this->_fd < 0 && errno == EINTR);
        if (this->_fd < 0) _unlikely {
            if (errno == ENOENT)
                throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseNotFound, path.filename().string());
            fail(path, "cannot open");
        }
        if (access == xnote::storage::sealed::Access::Create) (void)::fchmod(this->_fd, 0600); // an older file kept its mode
    #endif
}

xnote::storage::sealed::File::~File() noexcept
{
    this->close();
}

void xnote::storage::sealed::File::close(void) noexcept
{
    #ifdef _WIN32
        if (!this->_handle) return;
        (void)CloseHandle(static_cast<HANDLE>(this->_handle));
        this->_handle = nullptr;
    #else
        if (this->_fd < 0) return;
        (void)::close(this->_fd);
        this->_fd = -1;
    #endif
}

void xnote::storage::sealed::File::read(const std::uint64_t offset, const std::span<std::uint8_t> out)
{
    std::size_t done = 0;

    while (done < out.size()) {
        const std::size_t step = std::min(out.size() - done, IO_STEP);
        #ifdef _WIN32
            const std::uint64_t at = offset + done;
            OVERLAPPED overlapped = {};
            DWORD got = 0;

            overlapped.Offset = static_cast<DWORD>(at & 0xffffffffULL);
            overlapped.OffsetHigh = static_cast<DWORD>(at >> 32);
            if (!ReadFile(static_cast<HANDLE>(this->_handle), out.data() + done, static_cast<DWORD>(step), &got, &overlapped) && GetLastError() != ERROR_HANDLE_EOF) _unlikely
                fail(this->_path, "cannot read");
        #else
            const ssize_t got = ::pread(this->_fd, out.data() + done, step, static_cast<off_t>(offset + done));

            if (got < 0 && errno == EINTR) continue;
            if (got < 0) _unlikely
                fail(this->_path, "cannot read");
        #endif
        if (got == 0) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid, "truncated file");
        done += static_cast<std::size_t>(got);
    }
}

void xnote::storage::sealed::File::write(const std::uint64_t offset, const std::span<const std::uint8_t> bytes)
{
    std::size_t done = 0;

    while (done < bytes.size()) {
        const std::size_t step = std::min(bytes.size() - done, IO_STEP);
        #ifdef _WIN32
            const std::uint64_t at = offset + done;
            OVERLAPPED overlapped = {};
            DWORD put = 0;

            overlapped.Offset = static_cast<DWORD>(at & 0xffffffffULL);
            overlapped.OffsetHigh = static_cast<DWORD>(at >> 32);
            if (!WriteFile(static_cast<HANDLE>(this->_handle), bytes.data() + done, static_cast<DWORD>(step), &put, &overlapped) || put == 0) _unlikely
                fail(this->_path, "cannot write");
        #else
            const ssize_t put = ::pwrite(this->_fd, bytes.data() + done, step, static_cast<off_t>(offset + done));

            if (put < 0 && errno == EINTR) continue;
            if (put <= 0) _unlikely
                fail(this->_path, "cannot write");
        #endif
        done += static_cast<std::size_t>(put);
    }
}

void xnote::storage::sealed::File::append(const std::span<const std::uint8_t> bytes)
{
    this->write(this->_end, bytes);
    this->_end += bytes.size();
}

void xnote::storage::sealed::File::sync(void)
{
    #ifdef _WIN32
        if (!FlushFileBuffers(static_cast<HANDLE>(this->_handle))) _unlikely
            fail(this->_path, "cannot flush");
    #else
        int rc = 0;

        do {
            rc = ::fsync(this->_fd);
        } while (rc != 0 && errno == EINTR);
        if (rc != 0) _unlikely
            fail(this->_path, "cannot flush");
    #endif
}

std::uint64_t xnote::storage::sealed::File::size(void) const
{
    #ifdef _WIN32
        LARGE_INTEGER size = {};

        if (!GetFileSizeEx(static_cast<HANDLE>(this->_handle), &size)) _unlikely
            fail(this->_path, "cannot stat");
        return static_cast<std::uint64_t>(size.QuadPart);
    #else
        struct stat info = {};

        if (::fstat(this->_fd, &info) != 0) _unlikely
            fail(this->_path, "cannot stat");
        return static_cast<std::uint64_t>(info.st_size);
    #endif
}

void xnote::storage::sealed::File::replace(const std::filesystem::path& from, const std::filesystem::path& to)
{
    #ifdef _WIN32
        for (DWORD attempt = 1; !MoveFileExW(from.wstring().c_str(), to.wstring().c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH); ++attempt) {
            const DWORD error = GetLastError();

            // A reader without FILE_SHARE_DELETE (an antivirus, an indexer, a backup) holds the file for a moment
            if (attempt >= REPLACE_TRIES || (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION && error != ERROR_LOCK_VIOLATION)) _unlikely
                fail(to, "cannot replace");
            Sleep(REPLACE_WAIT_MS * attempt);
        }
    #else
        if (::rename(from.c_str(), to.c_str()) != 0) _unlikely
            fail(to, "cannot replace");
    #endif
}

void xnote::storage::sealed::File::syncFolder(const std::filesystem::path& folder) noexcept
{
    #ifdef _WIN32
        (void)folder; // MOVEFILE_WRITE_THROUGH flushed the rename
    #else
        const int fd = ::open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);

        if (fd < 0) return;
        (void)::fsync(fd);
        (void)::close(fd);
    #endif
}
