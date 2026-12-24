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
##  @file Libarchive.cpp

File Description:
##  Zip and tar through libarchive
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/container/Libarchive.hpp"
#include "xnote/crypto/SecureMemory.hpp" // xnote::crypto::memory::wipe
#include <archive_entry.h>               // archive_entry
#include <archive.h>                     // archive
#include <memory>                        // std::unique_ptr
#include <string>                        // std::string
#include <array>                         // std::array

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::transfer::container::Type;

namespace {
constexpr std::uint64_t READ_MAX = 2ULL << 30; // bytes of all the files of one archive (decompression bombs)
constexpr std::size_t ENTRY_MAX = 100000;

struct Free {
    void operator()(struct archive* handle) const noexcept      {archive_free(handle);};
    void operator()(struct archive_entry* entry) const noexcept {archive_entry_free(entry);};
};

void check(struct archive* handle, const int result, const char* step)
{
    if (result < ARCHIVE_WARN) throw ErrorException(ExternalCode::TransferFailure, std::string(step) + ": " + (archive_error_string(handle) != nullptr ? archive_error_string(handle) : "failed"));
}

la_ssize_t append(struct archive*, void* out, const void* buffer, size_t size)
{
    static_cast<xnote::crypto::SecureBuffer*>(out)->append({static_cast<const std::uint8_t*>(buffer), size});
    return static_cast<la_ssize_t>(size);
}

// The password as the NUL terminated text libarchive takes, wiped with the object
struct Secret {
    xnote::crypto::SecureBuffer text;

    explicit Secret(const xnote::crypto::SecureBuffer& password): text{password.clone()} {text.resize(text.size() + 1);};
    const char* get(void) const {return reinterpret_cast<const char*>(text.data());};
};
} // namespace

xnote::crypto::SecureBuffer xnote::transfer::container::archive::write(const std::vector<xnote::transfer::File>& files, const Type type, const int level, const xnote::crypto::SecureBuffer* password)
{
    xnote::crypto::SecureBuffer out;
    const std::unique_ptr<struct archive, Free> handle(archive_write_new());
    struct archive* a = handle.get();
    const std::string digit = std::to_string(level < 0 ? 0 : level > 9 ? 9 : level);

    if (a == nullptr) throw ErrorException(ExternalCode::TransferFailure, "archive_write_new");
    if (type == Type::Zip) {
        check(a, archive_write_set_format_zip(a), "zip");
        check(a, archive_write_set_options(a, level <= 0 ? "zip:compression=store" : ("zip:compression=deflate,zip:compression-level=" + digit).c_str()), "zip level");
        if (password != nullptr) {
            const Secret secret(*password);

            check(a, archive_write_set_options(a, "zip:encryption=aes256"), "zip encryption");
            check(a, archive_write_set_passphrase(a, secret.get()), "zip password");
        }
    } else {
        check(a, archive_write_set_format_pax_restricted(a), "tar");
        if (type == Type::TarGz) {
            check(a, archive_write_add_filter_gzip(a), "gzip");
            check(a, archive_write_set_filter_option(a, "gzip", "compression-level", digit.c_str()), "gzip level");
        } else {
            check(a, archive_write_add_filter_zstd(a), "zstd");
            check(a, archive_write_set_filter_option(a, "zstd", "compression-level", std::to_string(level < 1 ? 1 : level * 2).c_str()), "zstd level");
        }
    }
    check(a, archive_write_set_bytes_in_last_block(a, 1), "blocks");
    check(a, archive_write_open2(a, &out, nullptr, append, nullptr, nullptr), "open");
    for (const xnote::transfer::File& file: files) {
        const std::unique_ptr<struct archive_entry, Free> entry(archive_entry_new());

        archive_entry_set_pathname_utf8(entry.get(), file.name.c_str());
        archive_entry_set_size(entry.get(), static_cast<la_int64_t>(file.bytes.size()));
        archive_entry_set_filetype(entry.get(), AE_IFREG);
        archive_entry_set_perm(entry.get(), 0600);
        check(a, archive_write_header(a, entry.get()), "entry");
        if (!file.bytes.empty() && archive_write_data(a, file.bytes.data(), file.bytes.size()) != static_cast<la_ssize_t>(file.bytes.size())) throw ErrorException(ExternalCode::TransferFailure, "entry data");
    }
    check(a, archive_write_close(a), "close");
    return out;
}

std::vector<xnote::transfer::File> xnote::transfer::container::archive::read(const std::span<const std::uint8_t> bytes, const xnote::crypto::SecureBuffer* password)
{
    const std::unique_ptr<struct archive, Free> handle(archive_read_new());
    struct archive* a = handle.get();
    struct archive_entry* entry = nullptr;
    std::vector<xnote::transfer::File> files;
    std::array<std::uint8_t, 65536> block;
    std::uint64_t total = 0;
    const bool given = password != nullptr && !password->empty();

    if (a == nullptr) throw ErrorException(ExternalCode::TransferFailure, "archive_read_new");
    check(a, archive_read_support_format_zip(a), "zip");
    check(a, archive_read_support_format_tar(a), "tar");
    check(a, archive_read_support_filter_gzip(a), "gzip");
    check(a, archive_read_support_filter_zstd(a), "zstd");
    if (given) {
        const Secret secret(*password);

        check(a, archive_read_add_passphrase(a, secret.get()), "password");
    }
    if (archive_read_open_memory(a, bytes.data(), bytes.size()) != ARCHIVE_OK) throw ErrorException(ExternalCode::TransferInvalidFile, "not a readable archive");
    for (;;) {
        const int next = archive_read_next_header(a, &entry);

        if (next == ARCHIVE_EOF) break;
        if (next < ARCHIVE_WARN) throw ErrorException(ExternalCode::TransferInvalidFile, "broken archive entry");
        if (archive_entry_filetype(entry) != AE_IFREG) continue; // folders, links and devices are never created
        const char* name = archive_entry_pathname_utf8(entry);
        const bool encrypted = archive_entry_is_encrypted(entry) != 0;

        if (name == nullptr || !xnote::transfer::container::safeName(name)) throw ErrorException(ExternalCode::TransferInvalidFile, "unsafe entry name");
        if (encrypted && !given) throw ErrorException(ExternalCode::TransferPasswordRequired);
        if (files.size() >= ENTRY_MAX) throw ErrorException(ExternalCode::TransferInvalidFile, "too many entries");
        xnote::transfer::File file = {name, {}};

        for (;;) {
            const la_ssize_t got = archive_read_data(a, block.data(), block.size());

            if (got == 0) break;
            if (got < 0) throw ErrorException(encrypted ? ExternalCode::TransferWrongPassword : ExternalCode::TransferInvalidFile, "entry content");
            total += static_cast<std::uint64_t>(got);
            if (total > READ_MAX) throw ErrorException(ExternalCode::TransferInvalidFile, "the archive is too large once opened");
            file.bytes.append({block.data(), static_cast<std::size_t>(got)});
        }
        files.push_back(std::move(file));
    }
    xnote::crypto::memory::wipe(block.data(), block.size());
    return files;
}
