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
##  @file BlobFile.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobFile.hpp"
#include "xnote/storage/blobs/BlobType.hpp"
#include "xnote/storage/sealed/File.hpp"
#include "xnote/crypto/Envelope.hpp"
#include "xnote/crypto/Random.hpp"
#include "xnote/crypto/Aead.hpp"
#include <system_error>
#include <string_view>
#include <filesystem>
#include <algorithm>
#include <exception>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <array>
#include <bit>

namespace {

namespace blobs = xnote::storage::blobs;
namespace crypto = xnote::crypto;
using utils::exception::ExternalCode;

bool is_code(const utils::exception::IException& e, const ExternalCode code)
{
    return e.getCode() == static_cast<utils::exception::InternalCode>(code);
}

[[noreturn]] void raise(const ExternalCode code, const std::string& info)
{
    throw utils::exception::ErrorException(code, info);
}

// AAD of one record: AAD_BLOB || id || stream id || index (u64 big endian) || last (Envelope.hpp)
std::vector<std::uint8_t> record_aad(const std::string_view id, const std::span<const std::uint8_t> stream_id, const std::uint64_t index, const bool last)
{
    std::vector<std::uint8_t> aad;
    const std::string_view label = blobs::AAD_BLOB;

    aad.assign(label.begin(), label.end());
    aad.insert(aad.end(), id.begin(), id.end());
    aad.insert(aad.end(), stream_id.begin(), stream_id.end());
    for (int shift = 56; shift >= 0; shift -= 8)
        aad.push_back(static_cast<std::uint8_t>(index >> shift));
    aad.push_back(last ? 1 : 0);
    return aad;
}

// record `index` of the stream, plain text in a SecureBuffer; BlobDamaged when it does not open
crypto::SecureBuffer open_record(xnote::storage::sealed::File& in, const std::string_view id, const crypto::SecureBuffer& key, const std::span<const std::uint8_t> stream_id, const std::uint64_t index, const std::uint64_t count, const std::uint64_t stored)
{
    const std::uint64_t plain_size = index + 1 == count ? stored - index * crypto::CHUNK_SIZE : crypto::CHUNK_SIZE;
    std::vector<std::uint8_t> record(static_cast<std::size_t>(plain_size) + crypto::NONCE_SIZE + crypto::TAG_SIZE);
    crypto::SecureBuffer plain(static_cast<std::size_t>(plain_size));
    const std::vector<std::uint8_t> aad = record_aad(id, stream_id, index, index + 1 == count);

    in.read(16 + index * crypto::RECORD_SIZE, record);
    try {
        crypto::aead::decrypt(key, std::span<const std::uint8_t, crypto::NONCE_SIZE>(record.data(), crypto::NONCE_SIZE), aad,
            std::span<const std::uint8_t>(record.data() + crypto::NONCE_SIZE, static_cast<std::size_t>(plain_size)),
            std::span<const std::uint8_t, crypto::TAG_SIZE>(record.data() + crypto::NONCE_SIZE + plain_size, crypto::TAG_SIZE), plain.span());
    } catch (const utils::exception::IException& e) {
        if (is_code(e, ExternalCode::CryptoAuthFailed)) raise(ExternalCode::StorageBlobDamaged, "a record does not open");
        throw;
    }
    return plain;
}

}

bool xnote::storage::blobs::BlobFile::isId(const std::string_view id)
{
    return id.size() == xnote::storage::blobs::ID_SIZE && std::all_of(id.begin(), id.end(), [](const char c) {return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');});
}

std::string xnote::storage::blobs::BlobFile::newId(void)
{
    constexpr std::string_view hex = "0123456789abcdef";
    std::string out;

    for (const std::uint8_t byte: xnote::crypto::random::bytes(xnote::storage::blobs::ID_SIZE / 2)) {
        out += hex[byte >> 4];
        out += hex[byte & 0x0F];
    }
    return out;
}

std::filesystem::path xnote::storage::blobs::BlobFile::path(const std::filesystem::path& folder, const std::string_view id)
{
    if (!xnote::storage::blobs::BlobFile::isId(id)) _unlikely
        raise(ExternalCode::StorageInvalidId, "not a blob id");
    return folder / xnote::storage::blobs::FOLDER / std::string(id);
}

std::uint64_t xnote::storage::blobs::BlobFile::padme(const std::uint64_t size)
{
    std::uint64_t exponent = 0;
    std::uint64_t bits = 0;
    std::uint64_t mask = 0;

    if (size < 2) return size;
    exponent = static_cast<std::uint64_t>(std::bit_width(size)) - 1;
    bits = static_cast<std::uint64_t>(std::bit_width(exponent));
    mask = (1ULL << (exponent - bits)) - 1;
    return (size + mask) & ~mask;
}

std::uint64_t xnote::storage::blobs::BlobFile::storedSize(const std::uint64_t plain_size, const bool padded)
{
    return padded ? xnote::storage::blobs::BlobFile::padme(plain_size) : plain_size;
}

std::uint64_t xnote::storage::blobs::BlobFile::fileSize(const std::uint64_t plain_size, const bool sealed, const bool padded)
{
    return sealed ? xnote::crypto::envelope::sealedSize(xnote::storage::blobs::BlobFile::storedSize(plain_size, padded)) : plain_size;
}

std::uint64_t xnote::storage::blobs::BlobFile::recordCount(const std::uint64_t stored_size)
{
    return std::max<std::uint64_t>(1, (stored_size + xnote::crypto::CHUNK_SIZE - 1) / xnote::crypto::CHUNK_SIZE);
}

void xnote::storage::blobs::BlobFile::read(const std::filesystem::path& file, const std::string_view id, const std::uint64_t plain_size, const bool padded, const xnote::crypto::SecureBuffer* key, const xnote::storage::blobs::ByteRange range, const xnote::crypto::ByteSink& sink)
{
    const bool sealed = key != nullptr;
    std::unique_ptr<xnote::storage::sealed::File> in;

    if (plain_size == 0 || range.first > range.last || range.last >= plain_size) _unlikely
        raise(ExternalCode::StorageBlobRange, "outside the blob");
    try {
        in = std::make_unique<xnote::storage::sealed::File>(file, xnote::storage::sealed::Access::Read);
        if (in->size() != xnote::storage::blobs::BlobFile::fileSize(plain_size, sealed, padded)) _unlikely
            raise(ExternalCode::StorageBlobDamaged, "the size of the file does not match");
        if (!sealed) {
            std::vector<std::uint8_t> piece;

            for (std::uint64_t at = range.first; at <= range.last;) {
                const std::size_t length = static_cast<std::size_t>(std::min<std::uint64_t>(256 * 1024, range.last - at + 1));

                piece.resize(length);
                in->read(at, piece);
                sink(piece);
                at += length;
            }
            return;
        }
        std::array<std::uint8_t, xnote::crypto::STREAM_ID_SIZE> stream_id = {};
        const std::uint64_t stored = xnote::storage::blobs::BlobFile::storedSize(plain_size, padded);
        const std::uint64_t count = xnote::storage::blobs::BlobFile::recordCount(stored);

        in->read(0, stream_id);
        for (std::uint64_t index = range.first / xnote::crypto::CHUNK_SIZE; index <= range.last / xnote::crypto::CHUNK_SIZE; ++index) {
            const crypto::SecureBuffer plain = open_record(*in, id, *key, stream_id, index, count, stored);
            const std::uint64_t base = index * xnote::crypto::CHUNK_SIZE;
            const std::uint64_t from = std::max(range.first, base) - base;
            const std::uint64_t to = std::min(range.last, base + plain.size() - 1) - base + 1;

            sink(std::span<const std::uint8_t>(plain.data() + from, static_cast<std::size_t>(to - from)));
        }
    } catch (const utils::exception::IException& e) {
        if (is_code(e, ExternalCode::StorageBaseNotFound)) raise(ExternalCode::StorageBlobNotFound, "the file is gone");
        if (is_code(e, ExternalCode::StorageBaseInvalid)) raise(ExternalCode::StorageBlobDamaged, "the file is shorter than its records");
        throw;
    }
}

bool xnote::storage::blobs::BlobFile::owns(const std::filesystem::path& file, const std::string_view id, const xnote::crypto::SecureBuffer& key) noexcept
{
    try {
        xnote::storage::sealed::File in(file, xnote::storage::sealed::Access::Read);
        const std::uint64_t stored = xnote::crypto::envelope::plainSize(in.size());
        std::array<std::uint8_t, xnote::crypto::STREAM_ID_SIZE> stream_id = {};

        in.read(0, stream_id);
        (void)open_record(in, id, key, stream_id, 0, xnote::storage::blobs::BlobFile::recordCount(stored), stored);
        return true;
    } catch (...) {
        return false;
    }
}

bool xnote::storage::blobs::BlobFile::erase(const std::filesystem::path& file, const bool overwrite) noexcept
{
    std::error_code error;

    try {
        if (overwrite && std::filesystem::is_regular_file(file, error) && !std::filesystem::is_symlink(file, error)) {
            xnote::storage::sealed::File out(file, xnote::storage::sealed::Access::Update);
            const std::uint64_t size = out.size();

            for (std::uint64_t at = 0; at < size; at += xnote::crypto::CHUNK_SIZE) {
                const std::vector<std::uint8_t> noise = xnote::crypto::random::bytes(static_cast<std::size_t>(std::min<std::uint64_t>(xnote::crypto::CHUNK_SIZE, size - at)));

                out.write(at, noise);
            }
            out.sync();
        }
    } catch (...) {
    }
    (void)std::filesystem::remove(file, error);
    return !std::filesystem::exists(file, error);
}
