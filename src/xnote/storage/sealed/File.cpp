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

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/File.hpp"
#include <filesystem>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <string>
#include <span>

// The system calls (open_, close, readSome_, writeSome_, sync, size, replace, syncFolder, reason_): storage/platform/<os>/SealedFileIo.cpp

namespace {

constexpr std::size_t IO_STEP = 1 << 30; // largest read or write of one call

} // namespace

// StorageIo with the file name and the system message
void xnote::storage::sealed::File::fail_(const std::filesystem::path& path, const char* what)
{
    const std::string reason = File::reason_(); // first: the next calls may change the system error

    throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, std::string(what) + " " + path.filename().string() + ": " + reason);
}

xnote::storage::sealed::File::File(const std::filesystem::path& path, const xnote::storage::sealed::Access access)
: _path{path}
{
    this->open_(access);
}

xnote::storage::sealed::File::~File() noexcept
{
    this->close();
}

void xnote::storage::sealed::File::read(const std::uint64_t offset, const std::span<std::uint8_t> out)
{
    std::size_t done = 0;

    while (done < out.size()) {
        const std::size_t got = this->readSome_(offset + done, out.subspan(done, std::min(out.size() - done, IO_STEP)));

        if (got == 0) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid, "truncated file");
        done += got;
    }
}

void xnote::storage::sealed::File::write(const std::uint64_t offset, const std::span<const std::uint8_t> bytes)
{
    std::size_t done = 0;

    while (done < bytes.size())
        done += this->writeSome_(offset + done, bytes.subspan(done, std::min(bytes.size() - done, IO_STEP)));
}

void xnote::storage::sealed::File::append(const std::span<const std::uint8_t> bytes)
{
    this->write(this->_end, bytes);
    this->_end += bytes.size();
}
