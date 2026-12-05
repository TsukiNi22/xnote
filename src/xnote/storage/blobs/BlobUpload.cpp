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
##  @file BlobUpload.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobUpload.hpp"
#include "xnote/storage/blobs/BlobFile.hpp"
#include "xnote/storage/blobs/Sniff.hpp"
#include "xnote/storage/Sql.hpp"
#include <system_error>
#include <string_view>
#include <filesystem>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <span>

namespace {

using utils::exception::ExternalCode;

std::string media_type(const std::string_view declared)
{
    return std::string(declared.substr(0, declared.find(';')));
}

}

void xnote::storage::blobs::BlobUpload::start_(void)
{
    const xnote::storage::blobs::Sniffed sniffed = xnote::storage::blobs::Sniff::detect(this->_head.span(), this->_declared);
    std::error_code error;

    this->_mime = sniffed.mime;
    this->_type = sniffed.type;
    std::filesystem::create_directories(this->_part.parent_path(), error);
    this->_file = std::make_unique<xnote::storage::sealed::File>(this->_part, xnote::storage::sealed::Access::Create);
    if (this->_sealed) {
        const std::string_view label = xnote::storage::blobs::AAD_BLOB;
        std::vector<std::uint8_t> aad(label.begin(), label.end());

        aad.insert(aad.end(), this->_id.begin(), this->_id.end());
        this->_writer = std::make_unique<xnote::crypto::EnvelopeWriter>(this->_key, aad, [this](const std::span<const std::uint8_t> bytes) {this->_file->append(bytes);});
    }
    this->_started = true;
    this->emit_(this->_head.span());
    this->_head.clear();
}

void xnote::storage::blobs::BlobUpload::emit_(const std::span<const std::uint8_t> bytes)
{
    if (bytes.empty()) return;
    this->_digest.update(bytes);
    if (this->_writer) this->_writer->write(bytes);
    else this->_file->append(bytes);
}

void xnote::storage::blobs::BlobUpload::write(const std::span<const std::uint8_t> bytes)
{
    if (this->_done) _unlikely
        throw utils::exception::ErrorException(ExternalCode::CryptoInvalidState, "the upload is over");
    if (bytes.size() > this->_expected - this->_written) _unlikely
        throw utils::exception::ErrorException(ExternalCode::StorageBlobTooLarge, "more bytes than Content-Length");
    this->_written += bytes.size();
    if (this->_started) {
        this->emit_(bytes);
        return;
    }
    this->_head.append(bytes);
    if (this->_head.size() >= xnote::storage::blobs::SNIFF_SIZE) this->start_();
}

xnote::storage::blobs::Draft xnote::storage::blobs::BlobUpload::finish(void)
{
    xnote::storage::blobs::Draft draft;

    if (this->_done) _unlikely
        throw utils::exception::ErrorException(ExternalCode::CryptoInvalidState, "the upload is over");
    if (!this->_started) this->start_();
    if (this->_written != this->_expected) _unlikely
        throw utils::exception::ErrorException(ExternalCode::StorageBlobDamaged, "the body is shorter than Content-Length");
    if (this->_padded) {
        std::uint64_t pad = xnote::storage::blobs::BlobFile::padme(this->_written) - this->_written;
        const std::vector<std::uint8_t> zeros(static_cast<std::size_t>(std::min<std::uint64_t>(pad, 64 * 1024)), 0);

        while (pad > 0) {
            const std::size_t part = static_cast<std::size_t>(std::min<std::uint64_t>(pad, zeros.size()));

            this->_writer->write(std::span<const std::uint8_t>(zeros.data(), part)); // zeros are not part of the digest
            pad -= part;
        }
    }
    if (this->_writer) this->_writer->finish();
    this->_file->sync();
    this->_file.reset();
    this->_writer.reset();
    this->_done = true;
    draft.blob = {this->_id, this->_written, this->_mime, this->_type, xnote::storage::sql::now()};
    draft.hash = this->_digest.finish();
    return draft;
}

void xnote::storage::blobs::BlobUpload::abort(void) noexcept
{
    std::error_code error;

    this->_writer.reset();
    this->_file.reset();
    this->_head.clear();
    this->_done = true;
    (void)std::filesystem::remove(this->_part, error);
}

xnote::storage::blobs::BlobUpload::BlobUpload(const std::filesystem::path& folder, const std::string_view id, const std::string_view declared, const std::uint64_t expected, const xnote::crypto::SecureBuffer* key, const xnote::crypto::SecureBuffer* dedup_key, const bool padded)
: _part{folder / xnote::storage::blobs::FOLDER / (std::string(id) + xnote::storage::blobs::PART_SUFFIX)}, _id{id}, _declared{media_type(declared)}, _expected{expected}, _sealed{key != nullptr}, _padded{padded && key != nullptr},
  _digest{dedup_key ? xnote::storage::blobs::Digest(*dedup_key) : xnote::storage::blobs::Digest()}
{
    std::error_code error;

    if (expected > xnote::storage::blobs::MAX_BLOB) _unlikely
        throw utils::exception::ErrorException(ExternalCode::StorageBlobTooLarge, "over 4 GiB");
    if (!xnote::storage::blobs::BlobFile::isId(id)) _unlikely
        throw utils::exception::ErrorException(ExternalCode::StorageInvalidId, "not a blob id");
    std::filesystem::create_directories(this->_part.parent_path(), error);
    const std::filesystem::space_info space = std::filesystem::space(this->_part.parent_path(), error);

    if (!error && space.available < xnote::storage::blobs::BlobFile::fileSize(expected, this->_sealed, this->_padded)) _unlikely
        throw utils::exception::ErrorException(ExternalCode::StorageNoSpace, "the folder has less free space than Content-Length");
    if (key) this->_key = key->clone();
}

xnote::storage::blobs::BlobUpload::~BlobUpload() noexcept
{
    if (!this->_done) this->abort();
}
