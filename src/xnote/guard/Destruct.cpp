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
##  @file Destruct.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/guard/Destruct.hpp"
#include "xnote/crypto/Random.hpp"
#include <system_error>
#include <filesystem>
#include <functional>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <fstream>
#include <string>
#include <vector>
#include <span>

#define XNOTE_SHRED_CHUNK 65536 // bytes written at once

/* ------------------------------- helpers ------------------------------- */

namespace {

// one pass of random bytes over the whole file, flushed; false when the file cannot be written
bool overwrite(const std::filesystem::path& file, const std::uintmax_t size)
{
    std::vector<std::uint8_t> chunk(XNOTE_SHRED_CHUNK);
    std::fstream stream(file, std::ios::in | std::ios::out | std::ios::binary);
    std::uintmax_t left = size;

    if (!stream) return false;
    while (left > 0) {
        const std::size_t count = static_cast<std::size_t>(std::min<std::uintmax_t>(left, chunk.size()));

        try {
            xnote::crypto::random::fill(std::span<std::uint8_t>(chunk.data(), count));
        } catch (...) { // no generator: zeros still overwrite the key slots
            std::fill(chunk.begin(), chunk.end(), std::uint8_t(0));
        }
        if (!stream.write(reinterpret_cast<const char*>(chunk.data()), static_cast<std::streamsize>(count))) return false;
        left -= count;
    }
    stream.flush();
    return static_cast<bool>(stream);
}

} // namespace

/* ------------------------------- Destruct ------------------------------ */

std::uintmax_t xnote::guard::Destruct::shred(const std::filesystem::path& folder)
{
    std::error_code ec;
    std::uintmax_t written = 0;
    std::vector<std::filesystem::path> files;
    bool failed = false;

    if (!std::filesystem::exists(folder, ec)) return 0; // already gone: nothing to do (idempotent)
    if (!std::filesystem::is_directory(folder, ec))
        throw utils::exception::ErrorException(utils::exception::ExternalCode::GuardDestroy, "not a folder");
    for (std::filesystem::recursive_directory_iterator it(folder, std::filesystem::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec) && !it->is_symlink(ec)) files.push_back(it->path()); // a link is removed, never followed
    if (ec) failed = true;
    for (const std::filesystem::path& file: files) {
        const std::uintmax_t size = std::filesystem::file_size(file, ec);

        if (ec || !overwrite(file, size)) failed = true;
        else written += size;
        std::filesystem::resize_file(file, 0, ec);
    }
    std::filesystem::remove_all(folder, ec);
    if (ec) failed = true;
    if (failed || std::filesystem::exists(folder, ec))
        throw utils::exception::ErrorException(utils::exception::ExternalCode::GuardDestroy, "some files of the base could not be destroyed");
    return written;
}

void xnote::guard::Destruct::duress(const xnote::guard::DuressAction action, const std::filesystem::path& folder, const std::function<void(void)>& recreate)
{
    if (action == xnote::guard::DuressAction::Decoy) return;
    (void)xnote::guard::Destruct::shred(folder);
    std::filesystem::create_directories(folder);
    if (recreate) recreate();
}
