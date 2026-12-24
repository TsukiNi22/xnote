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
##  @file SealedFile.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/SealedFile.hpp"
#include "xnote/storage/blobs/BlobShred.hpp"
#include "xnote/storage/sealed/Format.hpp"
#include "xnote/crypto/EnvelopeReader.hpp"
#include "xnote/crypto/EnvelopeWriter.hpp"
#include "xnote/storage/sealed/File.hpp"
#include "xnote/crypto/Envelope.hpp"
#include "xnote/crypto/Random.hpp"
#include "xnote/crypto/Aead.hpp"
#include "xnote/crypto/Kdf.hpp"
#include <system_error>
#include <string_view>
#include <filesystem>
#include <algorithm>
#include <optional>
#include <climits>
#include <cstring>
#include <cstdint>
#include <cstddef>
#include <vector>
#include <string>
#include <array>
#include <span>

namespace {

namespace sealed = xnote::storage::sealed;

constexpr const char* FILE_BASE = "base.xnote";
constexpr const char* FILE_PREVIOUS = "base.prev";
constexpr const char* FILE_TMP = "base.xnote.tmp";
constexpr std::string_view INFO_REGION = "xnote/sealed/region";
constexpr std::size_t IO_CHUNK = 4 * 1024 * 1024; // copy, random fill and read of a region
constexpr std::size_t LENGTH_SIZE = 8; // N before the image

const std::array<std::uint8_t, 64 * 1024> ZEROS = {};

// How save writes a region
enum class Fill: std::uint8_t {
    Seal, // a new save salt and envelope of N || image || zeros under key
    Copy, // byte for byte from base.xnote
    Random, // random bytes (no duress, a wiped region)
};

struct Region {
    Fill fill = Fill::Random;
    std::span<const std::uint8_t> image; // Seal
    const xnote::crypto::SecureBuffer* key = nullptr; // Seal: data key
    std::uint64_t offset = 0; // Copy: offset in base.xnote
    std::uint64_t size = 0; // L
};

bool has_code(const utils::exception::IException& error, const utils::exception::ExternalCode code)
{
    return error.getCode() == static_cast<utils::exception::InternalCode>(code);
}

[[noreturn]] void fail(const utils::exception::ExternalCode code, const std::string& what)
{
    throw utils::exception::ErrorException(code, what);
}

std::span<const std::uint8_t> bytes_of(const std::string_view text)
{
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

// L of a region sealing an image of n bytes
std::uint64_t region_size(const std::uint64_t n)
{
    return sealed::SAVE_SALT_SIZE + xnote::crypto::envelope::sealedSize(sealed::format::padme(LENGTH_SIZE + n));
}

// The header bytes of an open file (magic and H checked, nothing else)
std::vector<std::uint8_t> read_raw(sealed::File& file)
{
    std::array<std::uint8_t, sealed::HEADER_BODY_OFFSET> prefix = {};
    std::vector<std::uint8_t> raw;

    file.read(0, prefix);
    raw.resize(sealed::format::headerSize(prefix));
    file.read(0, raw);
    return raw;
}

void put_slot(std::vector<std::uint8_t>& raw, const std::size_t index, const std::span<const std::uint8_t> slot)
{
    sealed::Header layout;

    layout.size = raw.size();
    std::copy(slot.begin(), slot.end(), raw.begin() + static_cast<std::ptrdiff_t>(sealed::format::slotOffset(layout, index)));
}

void put_check(std::vector<std::uint8_t>& raw)
{
    const std::array<std::uint8_t, sealed::CHECK_SIZE> check = sealed::format::headerCheck(raw);

    std::copy(check.begin(), check.end(), raw.end() - static_cast<std::ptrdiff_t>(sealed::CHECK_SIZE));
}

void put_counter(std::vector<std::uint8_t>& raw, const sealed::Counter& counter, const std::span<const std::uint8_t> file_id)
{
    const std::array<std::uint8_t, sealed::COUNTER_RECORD_SIZE> record = sealed::format::counterRecord(counter, file_id);

    std::copy(record.begin(), record.end(), raw.begin() + static_cast<std::ptrdiff_t>(sealed::format::counterOffset(counter)));
}

// Slot index of header: key and flags sealed under the passphrase key
std::array<std::uint8_t, sealed::SLOT_SIZE> seal_slot(const xnote::crypto::SecureBuffer& kek, const xnote::crypto::SecureBuffer& key, const std::uint8_t flags, const sealed::Header& header, const std::size_t index)
{
    xnote::crypto::SecureBuffer plain(sealed::SLOT_PLAIN_SIZE);
    std::array<std::uint8_t, sealed::SLOT_SIZE> slot = {};

    std::copy(key.begin(), key.end(), plain.begin());
    plain.data()[xnote::crypto::KEY_SIZE] = flags;

    const std::vector<std::uint8_t> bytes = xnote::crypto::aead::seal(kek, plain.span(), sealed::format::slotAad(header, index));

    if (bytes.size() != slot.size()) _unlikely
        fail(utils::exception::ExternalCode::StorageInvalidSpec, "slot size");
    std::copy(bytes.begin(), bytes.end(), slot.begin());
    return slot;
}

// Random bytes over the slots of file (but keep, which gets keep_bytes) and a new check, in place, fsync; false when it
// could not be done (a missing file counts as done)
bool overwrite_slots(const std::filesystem::path& path, const std::optional<std::size_t> keep, const std::span<const std::uint8_t> keep_bytes) noexcept
{
    std::error_code error;

    if (!std::filesystem::exists(path, error)) return !error;
    try {
        sealed::File file(path, sealed::Access::Update);
        std::vector<std::uint8_t> raw = read_raw(file);

        for (std::size_t i = 0; i < sealed::SLOT_COUNT; ++i) {
            std::array<std::uint8_t, sealed::SLOT_SIZE> slot = {};

            if (keep == i) {
                put_slot(raw, i, keep_bytes);
                continue;
            }
            xnote::crypto::random::fill(slot);
            put_slot(raw, i, slot);
        }
        put_check(raw);
        file.write(sealed::COUNTER_OFFSET, std::span<const std::uint8_t>(raw).subspan(sealed::COUNTER_OFFSET));
        file.sync();
    } catch (...) {
        return false;
    }
    return true;
}

// One region of a save, appended to out
void append_region(sealed::File& out, sealed::File* source, const sealed::Header& header, const std::size_t index, const Region& region)
{
    std::vector<std::uint8_t> chunk;

    if (region.fill == Fill::Seal) {
        const std::vector<std::uint8_t> salt = xnote::crypto::random::bytes(sealed::SAVE_SALT_SIZE);
        const xnote::crypto::SecureBuffer key = xnote::crypto::kdf::hkdf(*region.key, salt, bytes_of(INFO_REGION));
        const std::uint64_t padded = sealed::format::padme(LENGTH_SIZE + region.image.size());
        std::array<std::uint8_t, LENGTH_SIZE> length = {};
        std::uint64_t zeros = padded - LENGTH_SIZE - region.image.size();
        xnote::crypto::EnvelopeWriter writer(key, sealed::format::regionAad(header, index), [&out](const std::span<const std::uint8_t> bytes) {out.append(bytes);});

        for (std::size_t i = 0; i < LENGTH_SIZE; ++i)
            length[i] = static_cast<std::uint8_t>(region.image.size() >> ((LENGTH_SIZE - 1 - i) * 8));
        out.append(salt);
        writer.write(length);
        writer.write(region.image);
        while (zeros > 0) {
            const std::size_t step = static_cast<std::size_t>(std::min<std::uint64_t>(zeros, ZEROS.size()));

            writer.write(std::span<const std::uint8_t>(ZEROS.data(), step));
            zeros -= step;
        }
        writer.finish();
        return;
    }
    for (std::uint64_t done = 0; done < region.size;) {
        const std::size_t step = static_cast<std::size_t>(std::min<std::uint64_t>(region.size - done, IO_CHUNK));

        chunk.resize(step);
        if (region.fill == Fill::Copy)
            source->read(region.offset + done, chunk);
        else
            xnote::crypto::random::fill(chunk);
        out.append(chunk);
        done += step;
    }
}

// base.xnote.tmp (header, then both regions), fsync, rename over base.xnote, folder fsync; the header bytes written
std::vector<std::uint8_t> write_file(const std::filesystem::path& folder, sealed::Header& header, const std::array<Region, sealed::SLOT_COUNT>& regions)
{
    const std::filesystem::path file = folder / FILE_BASE;
    const std::filesystem::path tmp = folder / FILE_TMP;
    std::vector<std::uint8_t> raw;

    for (std::size_t i = 0; i < sealed::SLOT_COUNT; ++i)
        header.regionSizes[i] = regions[i].size;
    raw = sealed::format::serialize(header);
    header.size = raw.size();
    try {
        std::optional<sealed::File> source;

        if (regions[0].fill == Fill::Copy || regions[1].fill == Fill::Copy)
            source.emplace(file, sealed::Access::Read);
        {
            sealed::File out(tmp, sealed::Access::Create);

            out.append(raw);
            for (std::size_t i = 0; i < sealed::SLOT_COUNT; ++i)
                append_region(out, source ? &*source : nullptr, header, i, regions[i]);
            out.sync();
        }
        source.reset();
        sealed::File::replace(tmp, file);
    } catch (...) {
        std::error_code error;

        (void)std::filesystem::remove(tmp, error);
        throw;
    }
    sealed::File::syncFolder(folder);
    return raw;
}

}

/* ------------------------------ lifecycle ------------------------------ */

xnote::storage::sealed::SealedFile::~SealedFile() noexcept
{
    this->close();
}

void xnote::storage::sealed::SealedFile::close(void) noexcept
{
    this->_key.clear();
    this->_slot = 0;
    this->_wiped = false;
    this->_pending = false;
}

xnote::crypto::SecureBuffer xnote::storage::sealed::SealedFile::subKey(const std::string_view info) const
{
    if (this->_key.empty()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseClosed, "the base is not unsealed");
    return xnote::crypto::kdf::hkdf(this->_key, {}, std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(info.data()), info.size()));
}

xnote::storage::sealed::Header xnote::storage::sealed::SealedFile::probe(const std::filesystem::path& folder)
{
    xnote::storage::sealed::File file(folder / FILE_BASE, xnote::storage::sealed::Access::Read);
    const std::vector<std::uint8_t> raw = read_raw(file);

    return xnote::storage::sealed::format::parse(raw, file.size());
}

/* ------------------------------ create ------------------------------ */

void xnote::storage::sealed::SealedFile::create(const xnote::storage::sealed::CreateSpec& spec, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress, const std::span<const std::uint8_t> image, const std::span<const std::uint8_t> other)
{
    const std::filesystem::path file = this->_folder / FILE_BASE;
    const bool has_duress = spec.duress != xnote::storage::sealed::DuressAction::None;
    xnote::storage::sealed::Header header;
    std::array<Region, xnote::storage::sealed::SLOT_COUNT> regions = {};
    xnote::crypto::SecureBuffer key;
    xnote::crypto::SecureBuffer other_key;
    std::size_t real = 0;
    std::error_code error;

    this->close();
    header.mode = spec.mode;
    header.level = spec.level;
    header.maxFailures = spec.maxFailures;
    header.alias = spec.alias;
    header.displayName = spec.displayName;
    header.params = spec.params;
    header.counter = {1, 0};
    (void)xnote::storage::sealed::format::serialize(header); // the limits of the clear fields (StorageInvalidSpec)
    if (passphrase.empty()) _unlikely
        fail(utils::exception::ExternalCode::StorageInvalidSpec, "empty passphrase");
    if (has_duress && (!duress || duress->empty() || duress->equals(passphrase))) _unlikely
        fail(utils::exception::ExternalCode::StorageInvalidSpec, "the duress passphrase is missing or equal to the passphrase");
    if (image.empty() || (has_duress && other.empty())) _unlikely
        fail(utils::exception::ExternalCode::StorageInvalidSpec, "no image");
    if (image.size() > xnote::storage::sealed::IMAGE_MAX || other.size() > xnote::storage::sealed::IMAGE_MAX) _unlikely
        fail(utils::exception::ExternalCode::StorageTooLarge, "image over 1 GiB");
    try {
        xnote::crypto::kdf::check(spec.params);
    } catch (const utils::exception::IException& e) {
        if (!has_code(e, utils::exception::ExternalCode::CryptoInvalidParameters)) throw;
        fail(utils::exception::ExternalCode::StorageInvalidSpec, "Argon2id parameters out of range");
    }
    if (spec.params.memory > xnote::storage::sealed::ARGON2_MEMORY_CAP) _unlikely
        fail(utils::exception::ExternalCode::StorageInvalidSpec, "Argon2id memory over the cap");
    if (std::filesystem::exists(file, error) || std::filesystem::is_symlink(file, error)) _unlikely
        fail(utils::exception::ExternalCode::StorageBaseExists, "base.xnote exists");
    xnote::crypto::random::fill(header.fileId);
    xnote::crypto::random::fill(header.salt);
    real = static_cast<std::size_t>(xnote::crypto::random::uniform(xnote::storage::sealed::SLOT_COUNT));
    key = xnote::crypto::random::secret(xnote::crypto::KEY_SIZE);
    header.slots[real] = seal_slot(xnote::crypto::kdf::argon2id(passphrase, header.salt, header.params), key, 0, header, real);
    regions[real] = {Fill::Seal, image, &key, 0, region_size(image.size())};
    if (has_duress) {
        const std::uint8_t flags = spec.duress == xnote::storage::sealed::DuressAction::Wipe ? xnote::storage::sealed::SLOT_FLAG_WIPE : 0;

        other_key = xnote::crypto::random::secret(xnote::crypto::KEY_SIZE);
        header.slots[1 - real] = seal_slot(xnote::crypto::kdf::argon2id(*duress, header.salt, header.params), other_key, flags, header, 1 - real);
        regions[1 - real] = {Fill::Seal, other, &other_key, 0, region_size(other.size())};
    } else {
        xnote::crypto::random::fill(header.slots[1 - real]);
        regions[1 - real] = {Fill::Random, {}, nullptr, 0, xnote::storage::sealed::SAVE_SALT_SIZE + xnote::crypto::envelope::sealedSize(xnote::storage::sealed::PADDING_MIN)};
    }
    this->_raw = write_file(this->_folder, header, regions);
    this->_header = header;
    this->_key = std::move(key);
    this->_slot = real;
}

/* ------------------------------ unlock ------------------------------ */

xnote::storage::sealed::UnlockResult xnote::storage::sealed::SealedFile::unlock(const xnote::crypto::SecureBuffer& passphrase, xnote::crypto::SecureBuffer& image)
{
    xnote::storage::sealed::UnlockResult result;
    xnote::storage::sealed::Counter next;
    xnote::crypto::SecureBuffer kek;
    xnote::crypto::SecureBuffer plain;
    xnote::crypto::SecureBuffer key;
    std::optional<std::size_t> opened;
    bool wipe = false;
    int max = 0;

    // 1. header, nothing written
    this->close();
    this->readHeader_();
    max = this->_header.maxFailures;
    result.counterReset = !this->_header.counterValid;

    // 2. a destroy cut short
    if (max > 0 && this->_header.counter.failures >= static_cast<std::uint32_t>(max)) {
        this->destroy_();
        result.status = xnote::storage::sealed::UnlockStatus::Destroyed;
        return result;
    }

    // 3. the try counted before the KDF (best effort when the self-destruct is off)
    next = {this->_header.counter.seq + 1, std::min<std::uint32_t>(this->_header.counter.failures, UINT32_MAX - 1) + 1};
    this->countTry_(next, max);

    // 4. one KDF, both slots tried
    kek = xnote::crypto::kdf::argon2id(passphrase, this->_header.salt, this->_header.params);
    opened = this->openSlot_(kek, plain);

    // 5. no slot
    if (!opened) return this->refuse_(result, next.failures, max);

    // 6. one write: the counter back to 0 (and the wipe), then the region
    wipe = (plain.data()[xnote::crypto::KEY_SIZE] & xnote::storage::sealed::SLOT_FLAG_WIPE) != 0;
    key = xnote::crypto::SecureBuffer::from(plain.span().first(xnote::crypto::KEY_SIZE));
    plain.clear();
    next = {next.seq + 1, 0};
    this->commitOpen_(kek, key, *opened, wipe, next, max);
    if (wipe) this->wipeCopies_(*opened);
    this->_key = std::move(key);
    this->_slot = *opened;
    try {
        image = this->readRegion_();
    } catch (...) {
        this->close();
        throw;
    }
    result.status = xnote::storage::sealed::UnlockStatus::Opened;
    return result;
}

/* ------------------------------ save ------------------------------ */

void xnote::storage::sealed::SealedFile::save(const std::span<const std::uint8_t> image)
{
    xnote::storage::sealed::Header header = this->_header;
    std::array<Region, xnote::storage::sealed::SLOT_COUNT> regions = {};
    const std::size_t other = 1 - this->_slot;

    if (!this->isOpen()) _unlikely
        fail(utils::exception::ExternalCode::StorageBaseClosed, "sealed base");
    if (image.empty()) _unlikely
        fail(utils::exception::ExternalCode::StorageSql, "empty image");
    if (image.size() > xnote::storage::sealed::IMAGE_MAX) _unlikely
        fail(utils::exception::ExternalCode::StorageTooLarge, "image over 1 GiB");
    header.counter = {this->_header.counter.seq + 1, 0};
    header.counterValid = true;
    regions[this->_slot] = {Fill::Seal, image, &this->_key, 0, region_size(image.size())};
    regions[other] = {this->_wiped ? Fill::Random : Fill::Copy, {}, nullptr, xnote::storage::sealed::format::regionOffset(this->_header, other), this->_header.regionSizes[other]};
    this->_raw = write_file(this->_folder, header, regions);
    this->_header = header;
    this->_wiped = false;
    this->_pending = false;
}

void xnote::storage::sealed::SealedFile::setListing(const std::string& alias, const std::string& display_name, const int max_failures)
{
    xnote::storage::sealed::Header header = this->_header;

    if (!this->isOpen()) _unlikely
        fail(utils::exception::ExternalCode::StorageBaseClosed, "sealed base");
    header.alias = alias;
    header.displayName = display_name;
    header.maxFailures = max_failures;
    (void)xnote::storage::sealed::format::serialize(header); // StorageInvalidSpec
    this->_header = header;
    this->_pending = true;
}

/* ------------------------------ private ------------------------------ */

void xnote::storage::sealed::SealedFile::readHeader_(void)
{
    xnote::storage::sealed::File file(this->_folder / FILE_BASE, xnote::storage::sealed::Access::Read);
    std::vector<std::uint8_t> raw = read_raw(file);

    this->_header = xnote::storage::sealed::format::parse(raw, file.size());
    this->_raw = std::move(raw);
}

void xnote::storage::sealed::SealedFile::writeHeader_(const std::vector<std::uint8_t>& raw)
{
    xnote::storage::sealed::File file(this->_folder / FILE_BASE, xnote::storage::sealed::Access::Update);

    file.write(xnote::storage::sealed::COUNTER_OFFSET, std::span<const std::uint8_t>(raw).subspan(xnote::storage::sealed::COUNTER_OFFSET));
    file.sync();
}

void xnote::storage::sealed::SealedFile::countTry_(const xnote::storage::sealed::Counter& next, const int max)
{
    std::vector<std::uint8_t> raw = this->_raw;

    put_counter(raw, next, this->_header.fileId);
    try {
        const std::size_t at = xnote::storage::sealed::format::counterOffset(next);
        xnote::storage::sealed::File file(this->_folder / FILE_BASE, xnote::storage::sealed::Access::Update);

        file.write(at, std::span<const std::uint8_t>(raw).subspan(at, xnote::storage::sealed::COUNTER_RECORD_SIZE));
        file.sync();
    } catch (const utils::exception::IException& e) {
        if (max > 0 || !has_code(e, utils::exception::ExternalCode::StorageIo)) throw;
    }
    this->_raw = raw;
    this->_header.counter = next;
}

std::optional<std::size_t> xnote::storage::sealed::SealedFile::openSlot_(const xnote::crypto::SecureBuffer& kek, xnote::crypto::SecureBuffer& plain) const
{
    std::optional<std::size_t> opened;

    for (std::size_t i = 0; i < xnote::storage::sealed::SLOT_COUNT; ++i) {
        try {
            xnote::crypto::SecureBuffer bytes = xnote::crypto::aead::open(kek, this->_header.slots[i], xnote::storage::sealed::format::slotAad(this->_header, i));

            if (!opened && bytes.size() == xnote::storage::sealed::SLOT_PLAIN_SIZE) {
                opened = i;
                plain = std::move(bytes);
            }
        } catch (const utils::exception::IException& e) {
            if (!has_code(e, utils::exception::ExternalCode::CryptoAuthFailed) && !has_code(e, utils::exception::ExternalCode::CryptoTruncated)) throw;
        }
    }
    return opened;
}

xnote::storage::sealed::UnlockResult xnote::storage::sealed::SealedFile::refuse_(xnote::storage::sealed::UnlockResult result, const std::uint32_t failures, const int max)
{
    result.status = xnote::storage::sealed::UnlockStatus::WrongPassphrase;
    if (max == 0) return result;
    result.remaining = max - static_cast<int>(std::min<std::uint32_t>(failures, static_cast<std::uint32_t>(max)));
    if (*result.remaining > 0) return result;
    this->destroy_();
    result.status = xnote::storage::sealed::UnlockStatus::Destroyed;
    result.remaining.reset();
    return result;
}

void xnote::storage::sealed::SealedFile::commitOpen_(xnote::crypto::SecureBuffer& kek, const xnote::crypto::SecureBuffer& key, const std::size_t opened, const bool wipe, const xnote::storage::sealed::Counter& next, const int max)
{
    std::vector<std::uint8_t> raw = this->_raw;

    put_counter(raw, next, this->_header.fileId);
    if (wipe) {
        this->_header.slots[opened] = seal_slot(kek, key, 0, this->_header, opened);
        xnote::crypto::random::fill(this->_header.slots[1 - opened]);
        for (std::size_t i = 0; i < xnote::storage::sealed::SLOT_COUNT; ++i)
            put_slot(raw, i, this->_header.slots[i]);
    }
    kek.clear();
    put_check(raw);
    try {
        this->writeHeader_(raw);
    } catch (const utils::exception::IException& e) {
        if (max > 0 || !has_code(e, utils::exception::ExternalCode::StorageIo)) throw;
    }
    this->_raw = raw;
    this->_header.counter = next;
    this->_header.counterValid = true;
}

void xnote::storage::sealed::SealedFile::wipeCopies_(const std::size_t opened)
{
    (void)overwrite_slots(this->_folder / FILE_PREVIOUS, opened, this->_header.slots[opened]);
    if (!overwrite_slots(this->_folder / FILE_TMP, opened, this->_header.slots[opened])) {
        std::error_code error;

        (void)std::filesystem::remove(this->_folder / FILE_TMP, error); // a torn save: nothing to keep
    }
    this->_wiped = true;
    xnote::storage::blobs::BlobShred::start(this->_folder); // the real region's blob files: renamed now (as fast as without any), overwritten and removed behind the answer
}

void xnote::storage::sealed::SealedFile::destroy_(void) noexcept
{
    std::error_code error;

    this->close();
    for (const char* name: {FILE_BASE, FILE_PREVIOUS, FILE_TMP})
        (void)overwrite_slots(this->_folder / name, std::nullopt, {});
    for (const char* name: {FILE_TMP, FILE_PREVIOUS, FILE_BASE})
        (void)std::filesystem::remove(this->_folder / name, error);
    (void)std::filesystem::remove_all(this->_folder / "blobs", error);
}

xnote::crypto::SecureBuffer xnote::storage::sealed::SealedFile::readRegion_(void)
{
    const std::uint64_t offset = xnote::storage::sealed::format::regionOffset(this->_header, this->_slot);
    const std::uint64_t size = this->_header.regionSizes[this->_slot];
    xnote::storage::sealed::File file(this->_folder / FILE_BASE, xnote::storage::sealed::Access::Read);
    std::array<std::uint8_t, xnote::storage::sealed::SAVE_SALT_SIZE> salt = {};
    xnote::crypto::SecureBuffer out;

    file.read(offset, salt);
    try {
        const xnote::crypto::SecureBuffer key = xnote::crypto::kdf::hkdf(this->_key, salt, bytes_of(INFO_REGION));
        const std::uint64_t plain = xnote::crypto::envelope::plainSize(size - xnote::storage::sealed::SAVE_SALT_SIZE);
        xnote::crypto::EnvelopeReader reader(key, xnote::storage::sealed::format::regionAad(this->_header, this->_slot), [&out](const std::span<const std::uint8_t> bytes) {out.append(bytes);});
        std::vector<std::uint8_t> chunk;
        std::uint64_t length = 0;

        if (plain > xnote::storage::sealed::format::padme(LENGTH_SIZE + xnote::storage::sealed::IMAGE_MAX)) _unlikely
            fail(utils::exception::ExternalCode::StorageTooLarge, "region over 1 GiB");
        out.reserve(static_cast<std::size_t>(plain));
        for (std::uint64_t done = xnote::storage::sealed::SAVE_SALT_SIZE; done < size;) {
            const std::size_t step = static_cast<std::size_t>(std::min<std::uint64_t>(size - done, IO_CHUNK));

            chunk.resize(step);
            file.read(offset + done, chunk);
            reader.read(chunk);
            done += step;
        }
        reader.finish();
        if (out.size() < LENGTH_SIZE) _unlikely
            fail(utils::exception::ExternalCode::StorageBaseInvalid, "region too short");
        for (std::size_t i = 0; i < LENGTH_SIZE; ++i)
            length = (length << 8) | out.data()[i];
        if (length == 0 || length > out.size() - LENGTH_SIZE) _unlikely
            fail(utils::exception::ExternalCode::StorageBaseInvalid, "image size out of range");
        if (length > xnote::storage::sealed::IMAGE_MAX) _unlikely
            fail(utils::exception::ExternalCode::StorageTooLarge, "image over 1 GiB");
        std::memmove(out.data(), out.data() + LENGTH_SIZE, static_cast<std::size_t>(length));
        out.resize(static_cast<std::size_t>(length)); // the tail wiped
    } catch (const utils::exception::IException& e) {
        if (has_code(e, utils::exception::ExternalCode::CryptoAuthFailed) || has_code(e, utils::exception::ExternalCode::CryptoTruncated) || has_code(e, utils::exception::ExternalCode::CryptoInvalidState))
            fail(utils::exception::ExternalCode::StorageBaseInvalid, "damaged region");
        throw;
    }
    return out;
}
