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
##  @file BlobStore.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobStore.hpp"
#include "xnote/storage/blobs/BlobShred.hpp"
#include "xnote/storage/blobs/BlobFile.hpp"
#include "xnote/storage/sealed/File.hpp"
#include "xnote/crypto/Kdf.hpp"
#include <system_error>
#include <string_view>
#include <filesystem>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <utility>
#include <chrono>
#include <memory>
#include <string>
#include <vector>
#include <mutex>
#include <set>

namespace {

using utils::exception::ExternalCode;

std::span<const std::uint8_t> bytes_of(const std::string& text)
{
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

std::filesystem::path blobs_folder(const std::filesystem::path& folder)
{
    return folder / xnote::storage::blobs::FOLDER;
}

void prepare(const std::filesystem::path& folder)
{
    std::error_code error;

    std::filesystem::create_directories(blobs_folder(folder), error);
    (void)std::filesystem::permissions(blobs_folder(folder), std::filesystem::perms::owner_all, error);
    xnote::storage::blobs::BlobShred::finish(folder); // a duress wipe cut short by a crash
}

}

std::shared_ptr<xnote::storage::blobs::BlobUpload> xnote::storage::blobs::BlobStore::begin(const std::string_view declared, const std::uint64_t length)
{
    std::shared_lock lock(this->_lock);
    const std::string id = xnote::storage::blobs::BlobFile::newId();
    xnote::crypto::SecureBuffer key;
    std::size_t running = this->_uploads.load();

    if (this->_closed.load()) _unlikely
        throw utils::exception::ErrorException(ExternalCode::StorageBaseClosed, "the base is closed");
    do {
        if (running >= xnote::storage::blobs::MAX_UPLOADS) _unlikely
            throw utils::exception::ErrorException(ExternalCode::StorageBlobBusy, "two uploads are running");
    } while (!this->_uploads.compare_exchange_weak(running, running + 1));
    try {
        if (this->_sealed) {
            const std::string label = std::string(xnote::storage::blobs::LABEL_BLOB) + id;

            key = xnote::crypto::kdf::hkdf(this->_root, {}, bytes_of(label));
        }
        xnote::storage::blobs::BlobUpload* upload = new xnote::storage::blobs::BlobUpload(this->_folder, id, declared, length, this->_sealed ? &key : nullptr, this->_sealed ? &this->_dedup : nullptr, this->_padded);

        return std::shared_ptr<xnote::storage::blobs::BlobUpload>(upload, [this](xnote::storage::blobs::BlobUpload* done) {
            delete done;
            this->_uploads.fetch_sub(1);
        });
    } catch (...) {
        this->_uploads.fetch_sub(1);
        throw;
    }
}

void xnote::storage::blobs::BlobStore::publish(const xnote::storage::blobs::Draft& draft)
{
    const std::filesystem::path final = xnote::storage::blobs::BlobFile::path(this->_folder, draft.blob.id);

    xnote::storage::sealed::File::replace(final.parent_path() / (draft.blob.id + xnote::storage::blobs::PART_SUFFIX), final);
    xnote::storage::sealed::File::syncFolder(final.parent_path());
}

void xnote::storage::blobs::BlobStore::discard(const xnote::storage::blobs::Draft& draft) noexcept
{
    try {
        const std::filesystem::path final = xnote::storage::blobs::BlobFile::path(this->_folder, draft.blob.id);

        (void)xnote::storage::blobs::BlobFile::erase(final.parent_path() / (draft.blob.id + xnote::storage::blobs::PART_SUFFIX), this->_overwrite);
        (void)xnote::storage::blobs::BlobFile::erase(final, this->_overwrite);
    } catch (...) {
    }
}

void xnote::storage::blobs::BlobStore::read(const xnote::storage::blobs::Blob& blob, const xnote::storage::blobs::ByteRange range, const xnote::crypto::ByteSink& sink)
{
    const std::filesystem::path file = xnote::storage::blobs::BlobFile::path(this->_folder, blob.id);

    if (range.first > range.last || range.last >= blob.size) _unlikely
        throw utils::exception::ErrorException(ExternalCode::StorageBlobRange, "outside the blob");
    for (std::uint64_t at = range.first; at <= range.last;) {
        const std::uint64_t end = std::min(range.last, (at / xnote::crypto::CHUNK_SIZE + 1) * xnote::crypto::CHUNK_SIZE - 1);
        xnote::crypto::SecureBuffer window;

        { // decrypt one record under the shared lock, hand it to the sink after it is released: a slow client never holds close()
            std::shared_lock lock(this->_lock);
            xnote::crypto::SecureBuffer key;

            if (this->_closed.load()) _unlikely
                throw utils::exception::ErrorException(ExternalCode::StorageBaseClosed, "the base is closed");
            if (this->_sealed) {
                const std::string label = std::string(xnote::storage::blobs::LABEL_BLOB) + blob.id;

                key = xnote::crypto::kdf::hkdf(this->_root, {}, bytes_of(label));
            }
            window.reserve(static_cast<std::size_t>(end - at + 1));
            xnote::storage::blobs::BlobFile::read(file, blob.id, blob.size, this->_padded, this->_sealed ? &key : nullptr, {at, end}, [&window](const std::span<const std::uint8_t> bytes) {window.append(bytes);});
        }
        sink(window.span());
        at = end + 1;
    }
}

bool xnote::storage::blobs::BlobStore::erase(const std::string_view id) noexcept
{
    try {
        return xnote::storage::blobs::BlobFile::erase(xnote::storage::blobs::BlobFile::path(this->_folder, id), this->_overwrite);
    } catch (...) {
        return false;
    }
}

void xnote::storage::blobs::BlobStore::sweep(const std::set<std::string>& known)
{
    std::error_code error;
    const std::filesystem::file_time_type limit = std::filesystem::file_time_type::clock::now() - std::chrono::seconds(xnote::storage::blobs::ORPHAN_GRACE_SECONDS);
    std::vector<std::filesystem::path> gone;

    if (this->_closed.load()) return;
    for (const std::filesystem::directory_entry& entry: std::filesystem::directory_iterator(blobs_folder(this->_folder), error)) {
        const std::string name = entry.path().filename().string();
        const bool part = name.size() > std::string_view(xnote::storage::blobs::PART_SUFFIX).size() && name.ends_with(xnote::storage::blobs::PART_SUFFIX);
        std::error_code local;

        if (!entry.is_regular_file(local) || entry.is_symlink(local) || entry.last_write_time(local) > limit) continue; // too young: an upload may be about to publish it
        if (part) {
            gone.push_back(entry.path()); // an upload that never ended (a sealed one is ciphertext)
            continue;
        }
        if (!xnote::storage::blobs::BlobFile::isId(name) || known.contains(name)) continue;
        if (this->_sealed) {
            std::shared_lock lock(this->_lock);
            const std::string label = std::string(xnote::storage::blobs::LABEL_BLOB) + name;

            if (this->_closed.load()) return;
            // the other region of a duress base keeps its files here: only a file that opens under our key for this id is ours
            if (xnote::storage::blobs::BlobFile::owns(entry.path(), name, xnote::crypto::kdf::hkdf(this->_root, {}, bytes_of(label)))) gone.push_back(entry.path());
        } else gone.push_back(entry.path());
    }
    for (const std::filesystem::path& file: gone)
        (void)xnote::storage::blobs::BlobFile::erase(file, this->_overwrite);
}

xnote::crypto::SecureBuffer xnote::storage::blobs::BlobStore::blobKey(const std::string_view id) const
{
    std::shared_lock lock(this->_lock);

    if (this->_closed.load()) _unlikely
        throw utils::exception::ErrorException(ExternalCode::StorageBaseClosed, "the base is closed");
    if (!this->_sealed) return {};
    const std::string label = std::string(xnote::storage::blobs::LABEL_BLOB) + std::string(id);

    return xnote::crypto::kdf::hkdf(this->_root, {}, bytes_of(label));
}

void xnote::storage::blobs::BlobStore::close(void) noexcept
{
    this->_closed.store(true); // running uploads and reads see it at their next piece
    std::unique_lock lock(this->_lock);
    this->_root.clear();
    this->_dedup.clear();
}

xnote::storage::blobs::BlobStore::BlobStore(const std::filesystem::path& folder, const bool overwrite)
: _folder{folder}, _overwrite{overwrite}
{
    prepare(folder);
}

xnote::storage::blobs::BlobStore::BlobStore(const std::filesystem::path& folder, xnote::crypto::SecureBuffer root, xnote::crypto::SecureBuffer dedup, const bool padded)
: _folder{folder}, _sealed{true}, _padded{padded}, _overwrite{true}, _root{std::move(root)}, _dedup{std::move(dedup)}
{
    prepare(folder);
}

xnote::storage::blobs::BlobStore::~BlobStore() noexcept
{
    this->close();
}
