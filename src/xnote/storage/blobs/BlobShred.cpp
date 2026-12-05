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
##  @file BlobShred.cpp

File Description:
##  Out of band removal of the blobs folder of a wiped region
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobShred.hpp"
#include "xnote/storage/blobs/BlobFile.hpp"
#include "xnote/storage/blobs/BlobType.hpp"
#include "xnote/crypto/Random.hpp"
#include <system_error>
#include <string_view>
#include <filesystem>
#include <cstdint>
#include <utility>
#include <vector>
#include <thread>
#include <string>

namespace {

constexpr std::string_view PREFIX = "blobs.old-";

void run(std::filesystem::path folder) noexcept
{
    try {
        std::thread([folder = std::move(folder)]() {xnote::storage::blobs::BlobShred::purge(folder);}).detach();
    } catch (...) {
        /* no thread: the next open finishes it */
    }
}

}

void xnote::storage::blobs::BlobShred::start(const std::filesystem::path& base_folder) noexcept
{
    std::error_code error;
    const std::filesystem::path blobs = base_folder / xnote::storage::blobs::FOLDER;
    std::string name;

    try {
        if (!std::filesystem::is_directory(blobs, error)) return;
        for (const std::uint8_t byte: xnote::crypto::random::bytes(6)) {
            constexpr std::string_view hex = "0123456789abcdef";

            name += hex[byte >> 4];
            name += hex[byte & 0x0F];
        }
        const std::filesystem::path moved = base_folder / (std::string(PREFIX) + name);

        std::filesystem::rename(blobs, moved, error);
        if (error) return; // still named blobs: the next open removes what is in it
        (void)std::filesystem::create_directory(blobs, error);
        run(moved);
    } catch (...) {
        /* nothing to do: the wipe of the key is what protects the data */
    }
}

void xnote::storage::blobs::BlobShred::finish(const std::filesystem::path& base_folder) noexcept
{
    std::error_code error;

    try {
        for (const std::filesystem::directory_entry& entry: std::filesystem::directory_iterator(base_folder, error))
            if (entry.path().filename().string().starts_with(PREFIX) && entry.is_directory(error)) run(entry.path());
    } catch (...) {
    }
}

void xnote::storage::blobs::BlobShred::purge(const std::filesystem::path& folder) noexcept
{
    std::error_code error;
    std::vector<std::filesystem::path> files;

    try {
        for (std::filesystem::recursive_directory_iterator it(folder, std::filesystem::directory_options::skip_permission_denied, error), end; !error && it != end; it.increment(error))
            if (it->is_regular_file(error) && !it->is_symlink(error)) files.push_back(it->path());
        for (const std::filesystem::path& file: files)
            (void)xnote::storage::blobs::BlobFile::erase(file, true);
        (void)std::filesystem::remove_all(folder, error);
    } catch (...) {
    }
}
