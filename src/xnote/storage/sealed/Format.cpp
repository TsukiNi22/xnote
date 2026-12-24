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
##  @file Format.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/Format.hpp"
#include "xnote/storage/sealed/Format.hpp"
#include "xnote/crypto/SecureBuffer.hpp"
#include "xnote/crypto/Envelope.hpp"
#include "xnote/crypto/Kdf.hpp"
#include <string_view>
#include <algorithm>
#include <optional>
#include <cstdint>
#include <cstddef>
#include <vector>
#include <string>
#include <array>
#include <span>

namespace {

namespace sealed = xnote::storage::sealed;

constexpr std::size_t BINDING_END = 90; // end of the binding part (mode, level)
constexpr std::size_t TAIL_SIZE = sealed::SLOT_COUNT * sealed::SLOT_SIZE + 2 * 8 + sealed::CHECK_SIZE; // slots, L0 L1, check
constexpr std::size_t H_MIN = BINDING_END - sealed::HEADER_BODY_OFFSET + 1 + 1 + 1 + 1 + TAIL_SIZE; // alias of 1 byte, no display name
constexpr std::string_view INFO_HEADER = "xnote/sealed/header";
constexpr std::string_view INFO_COUNTER = "xnote/sealed/counter";

[[noreturn]] void invalid(const std::string& what)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid, what);
}

[[noreturn]] void bad_spec(const std::string& what)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageInvalidSpec, what);
}

std::span<const std::uint8_t> bytes_of(const std::string_view text)
{
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

std::uint64_t read_be(const std::span<const std::uint8_t> bytes, const std::size_t offset, const std::size_t size)
{
    std::uint64_t value = 0;

    for (std::size_t i = 0; i < size; ++i)
        value = (value << 8) | bytes[offset + i];
    return value;
}

void put_be(std::vector<std::uint8_t>& out, const std::uint64_t value, const std::size_t size)
{
    for (std::size_t i = size; i > 0; --i)
        out.push_back(static_cast<std::uint8_t>(value >> ((i - 1) * 8)));
}

void put(std::vector<std::uint8_t>& out, const std::span<const std::uint8_t> bytes)
{
    out.insert(out.end(), bytes.begin(), bytes.end());
}

// Well-formed UTF-8 (no overlong form, no surrogate, nothing above U+10FFFF) without a NUL
bool is_utf8(const std::string_view text)
{
    std::size_t i = 0;

    while (i < text.size()) {
        const std::uint8_t byte = static_cast<std::uint8_t>(text[i]);
        std::size_t length = 0;
        std::uint32_t code = 0;

        if (byte == 0) return false;
        if (byte < 0x80) {
            ++i;
            continue;
        }
        if ((byte & 0xe0) == 0xc0) {
            length = 2;
            code = byte & 0x1f;
        } else if ((byte & 0xf0) == 0xe0) {
            length = 3;
            code = byte & 0x0f;
        } else if ((byte & 0xf8) == 0xf0) {
            length = 4;
            code = byte & 0x07;
        } else return false;
        if (i + length > text.size()) return false;
        for (std::size_t k = 1; k < length; ++k) {
            const std::uint8_t next = static_cast<std::uint8_t>(text[i + k]);

            if ((next & 0xc0) != 0x80) return false;
            code = (code << 6) | (next & 0x3f);
        }
        if ((length == 2 && code < 0x80) || (length == 3 && code < 0x800) || (length == 4 && code < 0x10000)) return false;
        if (code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff)) return false;
        i += length;
    }
    return true;
}

// a is newer than b (serial number arithmetic: seq wraps after 2^32 writes)
bool newer(const std::uint32_t a, const std::uint32_t b)
{
    return static_cast<std::int32_t>(a - b) > 0;
}

std::array<std::uint8_t, sealed::COUNTER_CHECK_SIZE> counter_check(const sealed::Counter& counter, const std::span<const std::uint8_t> file_id)
{
    std::vector<std::uint8_t> ikm;
    std::array<std::uint8_t, sealed::COUNTER_CHECK_SIZE> check = {};

    put(ikm, file_id);
    put_be(ikm, counter.seq, 4);
    put_be(ikm, counter.failures, 4);

    const xnote::crypto::SecureBuffer out = xnote::crypto::kdf::hkdf(xnote::crypto::SecureBuffer::from(ikm), {}, bytes_of(INFO_COUNTER), check.size());

    std::copy(out.begin(), out.end(), check.begin());
    return check;
}

// The fields of fixed size: file id, salt, Argon2id parameters, mode, level, maxFailures
void parse_fixed(const std::span<const std::uint8_t> raw, std::size_t& at, sealed::Header& header)
{
    std::copy_n(raw.begin() + at, header.fileId.size(), header.fileId.begin());
    at += header.fileId.size();
    std::copy_n(raw.begin() + at, header.salt.size(), header.salt.begin());
    at += header.salt.size();
    header.params.memory = static_cast<std::uint32_t>(read_be(raw, at, 4));
    header.params.iterations = static_cast<std::uint32_t>(read_be(raw, at + 4, 4));
    header.params.lanes = static_cast<std::uint32_t>(read_be(raw, at + 8, 4));
    at += 12;
    if (raw[at] > 2 || (raw[at + 1] != 1 && raw[at + 1] != 3) || raw[at + 2] > sealed::MAX_FAILURES_MAX) _unlikely
        invalid("mode, level or maxFailures out of range");
    header.mode = static_cast<xnote::storage::Mode>(raw[at]);
    header.level = raw[at + 1];
    header.maxFailures = raw[at + 2];
    at += 3;
}

// The alias and the display name, each one behind its length
void parse_names(const std::span<const std::uint8_t> raw, std::size_t& at, sealed::Header& header)
{
    std::size_t length = raw[at++];

    if (length == 0 || length > sealed::ALIAS_MAX || at + length + 1 + TAIL_SIZE > raw.size()) _unlikely
        invalid("alias out of range");
    header.alias.assign(reinterpret_cast<const char*>(raw.data() + at), length);
    at += length;
    length = raw[at++];
    if (at + length + TAIL_SIZE != raw.size()) _unlikely
        invalid("header size does not match its fields");
    header.displayName.assign(reinterpret_cast<const char*>(raw.data() + at), length);
    at += length;
    if (!is_utf8(header.alias) || !is_utf8(header.displayName)) _unlikely
        invalid("alias or display name is not UTF-8");
}

// The slots, then the sizes of the two regions, which fill the rest of the file
void parse_regions(const std::span<const std::uint8_t> raw, std::size_t& at, const std::uint64_t file_size, sealed::Header& header)
{
    for (std::array<std::uint8_t, sealed::SLOT_SIZE>& slot: header.slots) {
        std::copy_n(raw.begin() + at, slot.size(), slot.begin());
        at += slot.size();
    }
    for (std::uint64_t& size: header.regionSizes) {
        size = read_be(raw, at, 8);
        at += 8;
        if (size < sealed::SAVE_SALT_SIZE || size > file_size) _unlikely
            invalid("region size out of range");
        try {
            if (xnote::crypto::envelope::plainSize(size - sealed::SAVE_SALT_SIZE) < 8) _unlikely
                invalid("region too small");
        } catch (const utils::exception::IException& error) {
            if (error.getCode() != static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::CryptoTruncated)) throw;
            invalid("region size is not an envelope size");
        }
    }
    if (header.regionSizes[0] > file_size - header.size || header.regionSizes[1] != file_size - header.size - header.regionSizes[0]) _unlikely
        invalid("file size does not match the header");
}

// The Argon2id parameters of the file, refused before anything is derived with them
void check_params(const sealed::Header& header)
{
    if (header.params.memory > sealed::ARGON2_MEMORY_CAP) _unlikely
        invalid("Argon2id memory over the cap");
    try {
        xnote::crypto::kdf::check(header.params);
    } catch (const utils::exception::IException& error) {
        if (error.getCode() != static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::CryptoInvalidParameters)) throw;
        invalid("Argon2id parameters out of range");
    }
}

}

/* ------------------------------- header ------------------------------- */

std::size_t xnote::storage::sealed::format::headerSize(const std::span<const std::uint8_t, xnote::storage::sealed::HEADER_BODY_OFFSET> prefix)
{
    const std::uint64_t version = read_be(prefix, xnote::storage::sealed::MAGIC.size(), 2);
    const std::uint64_t h = read_be(prefix, xnote::storage::sealed::HEADER_SIZE_OFFSET, 4);

    if (!std::equal(xnote::storage::sealed::MAGIC.begin(), xnote::storage::sealed::MAGIC.end(), prefix.begin(), [](const char a, const std::uint8_t b) {return static_cast<std::uint8_t>(a) == b;})) _unlikely
        invalid("not a sealed base");
    if (version > xnote::storage::sealed::FORMAT_VERSION) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSchemaTooNew, "sealed format " + std::to_string(version) + ", this xnote knows " + std::to_string(xnote::storage::sealed::FORMAT_VERSION));
    if (version == 0) _unlikely
        invalid("sealed format 0");
    if (h < H_MIN || h > xnote::storage::sealed::HEADER_MAX) _unlikely
        invalid("header size out of range");
    return xnote::storage::sealed::HEADER_BODY_OFFSET + static_cast<std::size_t>(h);
}

std::array<std::uint8_t, xnote::storage::sealed::CHECK_SIZE> xnote::storage::sealed::format::headerCheck(const std::span<const std::uint8_t> header)
{
    std::array<std::uint8_t, xnote::storage::sealed::CHECK_SIZE> check = {};
    xnote::crypto::SecureBuffer ikm;

    if (header.size() < xnote::storage::sealed::HEADER_BODY_OFFSET + xnote::storage::sealed::CHECK_SIZE) _unlikely
        invalid("header too short");
    ikm.reserve(header.size());
    ikm.append(header.first(xnote::storage::sealed::COUNTER_OFFSET));
    ikm.append(header.subspan(xnote::storage::sealed::HEADER_SIZE_OFFSET, header.size() - xnote::storage::sealed::CHECK_SIZE - xnote::storage::sealed::HEADER_SIZE_OFFSET));

    const xnote::crypto::SecureBuffer out = xnote::crypto::kdf::hkdf(ikm, {}, bytes_of(INFO_HEADER), check.size());

    std::copy(out.begin(), out.end(), check.begin());
    return check;
}

xnote::storage::sealed::Header xnote::storage::sealed::format::parse(const std::span<const std::uint8_t> bytes, const std::uint64_t file_size)
{
    xnote::storage::sealed::Header header;
    std::size_t at = xnote::storage::sealed::HEADER_BODY_OFFSET;
    std::optional<xnote::storage::sealed::Counter> counter;

    if (bytes.size() < xnote::storage::sealed::HEADER_BODY_OFFSET) _unlikely
        invalid("truncated header");
    header.size = xnote::storage::sealed::format::headerSize(bytes.first<xnote::storage::sealed::HEADER_BODY_OFFSET>());
    if (bytes.size() < header.size || file_size < header.size) _unlikely
        invalid("truncated header");

    const std::span<const std::uint8_t> raw = bytes.first(header.size);
    const std::array<std::uint8_t, xnote::storage::sealed::CHECK_SIZE> check = xnote::storage::sealed::format::headerCheck(raw);

    if (!std::equal(check.begin(), check.end(), raw.end() - xnote::storage::sealed::CHECK_SIZE)) _unlikely
        invalid("damaged header");
    parse_fixed(raw, at, header);
    parse_names(raw, at, header);
    parse_regions(raw, at, file_size, header);
    check_params(header);
    counter = xnote::storage::sealed::format::readCounter(raw, header.fileId);
    header.counterValid = counter.has_value();
    header.counter = counter.value_or(xnote::storage::sealed::Counter{});
    return header;
}

std::vector<std::uint8_t> xnote::storage::sealed::format::serialize(const xnote::storage::sealed::Header& header)
{
    std::vector<std::uint8_t> out;
    std::size_t h = 0;
    const xnote::storage::sealed::Counter previous = {header.counter.seq - 1, header.counter.failures};

    if (static_cast<std::uint8_t>(header.mode) > 2 || (header.level != 1 && header.level != 3)) _unlikely
        bad_spec("mode or level out of range");
    if (header.maxFailures < 0 || header.maxFailures > xnote::storage::sealed::MAX_FAILURES_MAX) _unlikely
        bad_spec("maxFailures out of range (0 to 50)");
    if (header.alias.empty() || header.alias.size() > xnote::storage::sealed::ALIAS_MAX || !is_utf8(header.alias)) _unlikely
        bad_spec("alias out of range (1 to 192 bytes of UTF-8)");
    if (header.displayName.size() > xnote::storage::sealed::DISPLAY_NAME_MAX || !is_utf8(header.displayName)) _unlikely
        bad_spec("display name out of range (0 to 255 bytes of UTF-8)");
    out.reserve(xnote::storage::sealed::HEADER_BODY_OFFSET + H_MIN + header.alias.size() + header.displayName.size());
    put(out, bytes_of(xnote::storage::sealed::MAGIC));
    put_be(out, xnote::storage::sealed::FORMAT_VERSION, 2);
    out.resize(xnote::storage::sealed::HEADER_SIZE_OFFSET); // counter records, written below
    h = BINDING_END - xnote::storage::sealed::HEADER_BODY_OFFSET + 3 + header.alias.size() + header.displayName.size() + TAIL_SIZE;
    put_be(out, h, 4);
    put(out, header.fileId);
    put(out, header.salt);
    put_be(out, header.params.memory, 4);
    put_be(out, header.params.iterations, 4);
    put_be(out, header.params.lanes, 4);
    out.push_back(static_cast<std::uint8_t>(header.mode));
    out.push_back(static_cast<std::uint8_t>(header.level));
    out.push_back(static_cast<std::uint8_t>(header.maxFailures));
    out.push_back(static_cast<std::uint8_t>(header.alias.size()));
    put(out, bytes_of(header.alias));
    out.push_back(static_cast<std::uint8_t>(header.displayName.size()));
    put(out, bytes_of(header.displayName));
    for (const std::array<std::uint8_t, xnote::storage::sealed::SLOT_SIZE>& slot: header.slots)
        put(out, slot);
    for (const std::uint64_t size: header.regionSizes)
        put_be(out, size, 8);
    out.resize(out.size() + xnote::storage::sealed::CHECK_SIZE);
    for (const xnote::storage::sealed::Counter& counter: {previous, header.counter}) {
        const std::array<std::uint8_t, xnote::storage::sealed::COUNTER_RECORD_SIZE> record = xnote::storage::sealed::format::counterRecord(counter, header.fileId);

        std::copy(record.begin(), record.end(), out.begin() + static_cast<std::ptrdiff_t>(xnote::storage::sealed::format::counterOffset(counter)));
    }

    const std::array<std::uint8_t, xnote::storage::sealed::CHECK_SIZE> check = xnote::storage::sealed::format::headerCheck(out);

    std::copy(check.begin(), check.end(), out.end() - xnote::storage::sealed::CHECK_SIZE);
    return out;
}

/* ------------------------------- counter ------------------------------- */

std::optional<xnote::storage::sealed::Counter> xnote::storage::sealed::format::readCounter(const std::span<const std::uint8_t> header, const std::span<const std::uint8_t> file_id)
{
    std::optional<xnote::storage::sealed::Counter> best;

    if (header.size() < xnote::storage::sealed::HEADER_SIZE_OFFSET) _unlikely
        return best;
    for (std::size_t i = 0; i < 2; ++i) {
        const std::size_t at = xnote::storage::sealed::COUNTER_OFFSET + i * xnote::storage::sealed::COUNTER_RECORD_SIZE;
        const xnote::storage::sealed::Counter counter = {static_cast<std::uint32_t>(read_be(header, at, 4)), static_cast<std::uint32_t>(read_be(header, at + 4, 4))};
        const std::array<std::uint8_t, xnote::storage::sealed::COUNTER_CHECK_SIZE> check = counter_check(counter, file_id);

        if (!std::equal(check.begin(), check.end(), header.begin() + static_cast<std::ptrdiff_t>(at + 8))) continue;
        if (!best || newer(counter.seq, best->seq))
            best = counter;
    }
    return best;
}

std::array<std::uint8_t, xnote::storage::sealed::COUNTER_RECORD_SIZE> xnote::storage::sealed::format::counterRecord(const xnote::storage::sealed::Counter& counter, const std::span<const std::uint8_t> file_id)
{
    std::array<std::uint8_t, xnote::storage::sealed::COUNTER_RECORD_SIZE> record = {};
    std::vector<std::uint8_t> head;
    const std::array<std::uint8_t, xnote::storage::sealed::COUNTER_CHECK_SIZE> check = counter_check(counter, file_id);

    put_be(head, counter.seq, 4);
    put_be(head, counter.failures, 4);
    std::copy(head.begin(), head.end(), record.begin());
    std::copy(check.begin(), check.end(), record.begin() + 8);
    return record;
}

/* ------------------------------- authenticated data ------------------------------- */

std::vector<std::uint8_t> xnote::storage::sealed::format::binding(const xnote::storage::sealed::Header& header)
{
    std::vector<std::uint8_t> out;

    out.reserve(xnote::storage::sealed::COUNTER_OFFSET + BINDING_END - xnote::storage::sealed::HEADER_BODY_OFFSET + 8);
    put(out, bytes_of(xnote::storage::sealed::MAGIC));
    put_be(out, xnote::storage::sealed::FORMAT_VERSION, 2);
    put(out, header.fileId);
    put(out, header.salt);
    put_be(out, header.params.memory, 4);
    put_be(out, header.params.iterations, 4);
    put_be(out, header.params.lanes, 4);
    out.push_back(static_cast<std::uint8_t>(header.mode));
    out.push_back(static_cast<std::uint8_t>(header.level));
    return out;
}

std::vector<std::uint8_t> xnote::storage::sealed::format::slotAad(const xnote::storage::sealed::Header& header, const std::size_t slot)
{
    std::vector<std::uint8_t> out = xnote::storage::sealed::format::binding(header);

    put(out, bytes_of("slot"));
    out.push_back(static_cast<std::uint8_t>(slot));
    return out;
}

std::vector<std::uint8_t> xnote::storage::sealed::format::regionAad(const xnote::storage::sealed::Header& header, const std::size_t region)
{
    std::vector<std::uint8_t> out = xnote::storage::sealed::format::binding(header);

    put(out, bytes_of("region"));
    out.push_back(static_cast<std::uint8_t>(region));
    return out;
}

/* ------------------------------- body ------------------------------- */

std::uint64_t xnote::storage::sealed::format::padme(const std::uint64_t size)
{
    std::uint64_t exponent = 0;
    std::uint64_t bits = 0;
    std::uint64_t mask = 0;

    if (size <= xnote::storage::sealed::PADDING_MIN) return xnote::storage::sealed::PADDING_MIN;
    exponent = 63 - static_cast<std::uint64_t>(__builtin_clzll(size)); // floor(log2(size))
    bits = 64 - static_cast<std::uint64_t>(__builtin_clzll(exponent)); // floor(log2(exponent)) + 1
    mask = (1ULL << (exponent - bits)) - 1;
    return (size + mask) & ~mask;
}
