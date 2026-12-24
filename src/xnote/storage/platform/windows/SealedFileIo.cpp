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
##  System calls of one file of a sealed base on Windows
\**************************************************************/

#include <windows.h> // xstyle: ignore CPP-INCLUDE-ORDER (windows.h before libutils, its _unused macro breaks winioctl.h)
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/File.hpp"
#include <system_error>
#include <filesystem>
#include <string>

namespace {

constexpr DWORD REPLACE_TRIES = 10; // MoveFileExW refused by a reader of the target: 1.1 s of waits at most
constexpr DWORD REPLACE_WAIT_MS = 25; // wait before the try n + 1: n times this

// The HANDLE kept as an integer in the header (INVALID_HANDLE_VALUE is -1)
HANDLE native(const std::intptr_t handle)
{
    return reinterpret_cast<HANDLE>(handle);
}

// The position of a read or a write (the file pointer is never used)
OVERLAPPED at(const std::uint64_t offset)
{
    OVERLAPPED overlapped = {};

    overlapped.Offset = static_cast<DWORD>(offset & 0xffffffffULL);
    overlapped.OffsetHigh = static_cast<DWORD>(offset >> 32);
    return overlapped;
}

} // namespace

std::string xnote::storage::sealed::File::reason_(void) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return std::system_category().message(static_cast<int>(GetLastError()));
}

void xnote::storage::sealed::File::open_(const xnote::storage::sealed::Access access)
{
    DWORD rights = GENERIC_READ;
    DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    DWORD disposition = OPEN_EXISTING;
    HANDLE handle = INVALID_HANDLE_VALUE;

    if (access != xnote::storage::sealed::Access::Read) rights |= GENERIC_WRITE;
    if (access == xnote::storage::sealed::Access::Create) {
        share = FILE_SHARE_READ | FILE_SHARE_DELETE; // nobody writes the new file beside us
        disposition = CREATE_ALWAYS;
    }
    handle = CreateFileW(this->_path.wstring().c_str(), rights, share, nullptr, disposition, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) _unlikely {
        const DWORD code = GetLastError();

        if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND)
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseNotFound, this->_path.filename().string());
        this->fail_(this->_path, "cannot open");
    }
    this->_handle = reinterpret_cast<std::intptr_t>(handle);
}

void xnote::storage::sealed::File::close(void) noexcept
{
    if (this->_handle == -1) return;
    (void)CloseHandle(native(this->_handle));
    this->_handle = -1;
}

std::size_t xnote::storage::sealed::File::readSome_(const std::uint64_t offset, const std::span<std::uint8_t> out)
{
    OVERLAPPED overlapped = at(offset);
    DWORD got = 0;

    if (!ReadFile(native(this->_handle), out.data(), static_cast<DWORD>(out.size()), &got, &overlapped) && GetLastError() != ERROR_HANDLE_EOF) _unlikely
        this->fail_(this->_path, "cannot read");
    return got;
}

std::size_t xnote::storage::sealed::File::writeSome_(const std::uint64_t offset, const std::span<const std::uint8_t> bytes)
{
    OVERLAPPED overlapped = at(offset);
    DWORD put = 0;

    if (!WriteFile(native(this->_handle), bytes.data(), static_cast<DWORD>(bytes.size()), &put, &overlapped) || put == 0) _unlikely
        this->fail_(this->_path, "cannot write");
    return put;
}

void xnote::storage::sealed::File::sync(void)
{
    if (!FlushFileBuffers(native(this->_handle))) _unlikely
        this->fail_(this->_path, "cannot flush");
}

std::uint64_t xnote::storage::sealed::File::size(void) const
{
    LARGE_INTEGER size = {};

    if (!GetFileSizeEx(native(this->_handle), &size)) _unlikely
        this->fail_(this->_path, "cannot stat");
    return static_cast<std::uint64_t>(size.QuadPart);
}

void xnote::storage::sealed::File::replace(const std::filesystem::path& from, const std::filesystem::path& to)
{
    for (DWORD attempt = 1; !MoveFileExW(from.wstring().c_str(), to.wstring().c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH); ++attempt) {
        const DWORD error = GetLastError();

        // A reader without FILE_SHARE_DELETE (an antivirus, an indexer, a backup) holds the file for a moment
        if (attempt >= REPLACE_TRIES || (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION && error != ERROR_LOCK_VIOLATION)) _unlikely
            this->fail_(to, "cannot replace");
        Sleep(REPLACE_WAIT_MS * attempt);
    }
}

void xnote::storage::sealed::File::syncFolder(const std::filesystem::path& folder) noexcept // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    (void)folder; // MOVEFILE_WRITE_THROUGH flushed the rename
}
