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
##  @file SevenZip.cpp

File Description:
##  7z reader and writer (LZMA2, AES-256)
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/container/Container.hpp" // xnote::transfer::container::safeName
#include "xnote/transfer/container/SevenZip.hpp"
#include "xnote/crypto/Random.hpp"                // xnote::crypto::random
#include <openssl/evp.h>                          // EVP_CIPHER_CTX, EVP_MD_CTX
#include <algorithm>                              // std::equal, std::min
#include <lzma.h>                                 // lzma_raw_buffer_encode, lzma_raw_decoder, lzma_crc32
#include <memory>                                 // std::unique_ptr
#include <string>                                 // std::string
#include <array>                                  // std::array

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::crypto::SecureBuffer;

namespace {
constexpr std::array<std::uint8_t, 6> SIGNATURE = {'7', 'z', 0xBC, 0xAF, 0x27, 0x1C};
constexpr std::uint64_t UNPACK_MAX = 2ULL << 30;
constexpr std::uint64_t COUNT_MAX = 100000;
constexpr std::uint64_t HEADER_MAX = 64ULL << 20; // of a compressed header: the names of COUNT_MAX files fit
constexpr std::size_t KEYS_MAX = 16; // couples of salt and rounds a file may ask a key for
constexpr int CYCLES = 19; // the 7-Zip default
constexpr int CYCLES_MAX = 24; // a file cannot ask for more work
constexpr std::uint64_t LZMA1_ID = 0x030101;
constexpr std::uint64_t LZMA2_ID = 0x21;
constexpr std::uint64_t AES_ID = 0x06F10701;

enum Id: std::uint8_t {End = 0x00, Header = 0x01, Streams = 0x04, Files = 0x05, Pack = 0x06, Unpack = 0x07, SubStreams = 0x08, Size = 0x09, Crc = 0x0A, Folder = 0x0B,
    CodersUnpackSize = 0x0C, NumUnpackStream = 0x0D, EmptyStream = 0x0E, EmptyFile = 0x0F, Name = 0x11, EncodedHeader = 0x17};

struct Coder {
    std::uint64_t id = 0;
    std::vector<std::uint8_t> props;
};

struct FolderInfo {
    std::vector<Coder> coders;
    std::vector<std::pair<std::uint64_t, std::uint64_t>> binds; // input of a coder, output that feeds it
    std::vector<std::uint64_t> sizes; // unpack size of each coder
    std::uint64_t streams = 1; // files in the folder
    std::uint32_t crc = 0;
    bool hasCrc = false;
    bool encrypted = false;
};

struct StreamsInfo {
    std::uint64_t packPos = 0;
    std::vector<std::uint64_t> packSizes;
    std::vector<FolderInfo> folders;
    std::vector<std::uint64_t> sizes; // of each file
    std::vector<std::pair<bool, std::uint32_t>> crcs; // of each file
};

[[noreturn]] void bad(const char* what)                         {throw ErrorException(ExternalCode::TransferInvalidFile, std::string("7z: ") + what);}
std::uint32_t crc_of(const std::span<const std::uint8_t> bytes) {return lzma_crc32(bytes.data(), bytes.size(), 0);}

// The keys already derived: one derivation per couple of salt and rounds
struct Key {
    std::vector<std::uint8_t> salt;
    int cycles = 0;
    SecureBuffer key;
};

struct Keys {
    std::vector<Key> known;
    bool refused = false; // the file asked for more than KEYS_MAX
};

// ---------------- Crypto ---------------- //

// The 7zAES key: SHA-256 over 2^cycles rounds of salt, password in UTF-16LE and round counter
SecureBuffer derive(const SecureBuffer& password, const std::span<const std::uint8_t> salt, const int cycles)
{
    SecureBuffer wide;
    SecureBuffer key(32);
    std::array<std::uint8_t, 8> counter = {};

    wide.reserve(password.size() * 2 + 4);
    for (std::size_t i = 0; i < password.size();) { // UTF-8 to UTF-16LE
        const std::uint8_t first = password[i++];
        const int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
        std::uint32_t code = more == 0 ? first : first & (0x3F >> more);

        for (int k = 0; k < more && i < password.size(); k++)
            code = (code << 6) | (password[i++] & 0x3F);
        const std::uint16_t high = code > 0xFFFF ? static_cast<std::uint16_t>(0xD800 + ((code - 0x10000) >> 10)) : static_cast<std::uint16_t>(code);
        const std::array<std::uint8_t, 4> units = {static_cast<std::uint8_t>(high), static_cast<std::uint8_t>(high >> 8), static_cast<std::uint8_t>((code - 0x10000) & 0xFF), static_cast<std::uint8_t>(0xDC | (((code - 0x10000) >> 8) & 0x3))};

        wide.append({units.data(), code > 0xFFFF ? 4U : 2U});
    }
    const std::unique_ptr<EVP_MD_CTX, void (*)(EVP_MD_CTX*)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);

    if (ctx == nullptr || EVP_DigestInit_ex(ctx.get(), EVP_sha256(), nullptr) != 1) throw ErrorException(ExternalCode::TransferFailure, "SHA-256");
    for (std::uint64_t round = 0; round < (1ULL << cycles); round++) {
        EVP_DigestUpdate(ctx.get(), salt.data(), salt.size());
        EVP_DigestUpdate(ctx.get(), wide.data(), wide.size());
        EVP_DigestUpdate(ctx.get(), counter.data(), counter.size());
        for (std::uint8_t& byte: counter)
            if (++byte != 0) break;
    }
    if (EVP_DigestFinal_ex(ctx.get(), key.data(), nullptr) != 1) throw ErrorException(ExternalCode::TransferFailure, "SHA-256");
    return key;
}

// AES-256-CBC without padding: the input is a multiple of 16 bytes
SecureBuffer aes(const SecureBuffer& key, const std::array<std::uint8_t, 16>& iv, const std::span<const std::uint8_t> in, const bool encrypt)
{
    const std::unique_ptr<EVP_CIPHER_CTX, void (*)(EVP_CIPHER_CTX*)> ctx(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    SecureBuffer out(in.size());
    int done = 0;

    if (in.size() % 16 != 0 || in.size() > 0x7FFFFFFF) bad("encrypted data");
    if (ctx == nullptr || EVP_CipherInit_ex(ctx.get(), EVP_aes_256_cbc(), nullptr, key.data(), iv.data(), encrypt ? 1 : 0) != 1) throw ErrorException(ExternalCode::TransferFailure, "AES");
    EVP_CIPHER_CTX_set_padding(ctx.get(), 0);
    if (!in.empty() && EVP_CipherUpdate(ctx.get(), out.data(), &done, in.data(), static_cast<int>(in.size())) != 1) throw ErrorException(ExternalCode::TransferFailure, "AES");
    return out;
}

// ---------------- Writing ---------------- //

void number(std::vector<std::uint8_t>& out, std::uint64_t value)
{
    std::uint8_t first = 0;
    std::uint8_t mask = 0x80;
    int count = 0;

    for (; count < 8; count++) {
        if (value < (1ULL << (7 * (count + 1)))) {
            first |= static_cast<std::uint8_t>(value >> (8 * count));
            break;
        }
        first |= mask;
        mask >>= 1;
    }
    out.push_back(first);
    for (; count > 0; count--, value >>= 8)
        out.push_back(static_cast<std::uint8_t>(value));
}

void little(std::vector<std::uint8_t>& out, std::uint64_t value, const int width)
{
    for (int i = 0; i < width; i++, value >>= 8)
        out.push_back(static_cast<std::uint8_t>(value));
}

// Encrypts data in place of itself, returns the properties of the coder
Coder seal_with(SecureBuffer& data, const SecureBuffer& password)
{
    const std::vector<std::uint8_t> random = xnote::crypto::random::bytes(32);
    std::array<std::uint8_t, 16> iv = {};
    Coder coder = {AES_ID, {static_cast<std::uint8_t>(CYCLES | 0xC0), 0xFF}};

    std::copy(random.begin() + 16, random.end(), iv.begin());
    coder.props.insert(coder.props.end(), random.begin(), random.end()); // salt then iv
    data.resize((data.size() + 15) / 16 * 16);
    data = aes(derive(password, {random.data(), 16}, CYCLES), iv, data.span(), true);
    return coder;
}

void put_coder(std::vector<std::uint8_t>& out, const Coder& coder)
{
    const int width = coder.id > 0xFFFFFF ? 4 : coder.id > 0xFFFF ? 3 : coder.id > 0xFF ? 2 : 1;

    out.push_back(static_cast<std::uint8_t>(width | (coder.props.empty() ? 0 : 0x20)));
    for (int i = width - 1; i >= 0; i--)
        out.push_back(static_cast<std::uint8_t>(coder.id >> (8 * i)));
    if (!coder.props.empty()) {
        number(out, coder.props.size());
        out.insert(out.end(), coder.props.begin(), coder.props.end());
    }
}

// PackInfo and UnpackInfo of one folder of one or two coders (AES first, then the compression)
void put_streams(std::vector<std::uint8_t>& out, const std::uint64_t pos, const std::uint64_t packed, const std::vector<Coder>& coders, const std::vector<std::uint64_t>& sizes, const std::uint32_t* crc)
{
    out.push_back(Pack);
    number(out, pos);
    number(out, 1);
    out.push_back(Size);
    number(out, packed);
    out.push_back(End);
    out.push_back(Unpack);
    out.push_back(Folder);
    number(out, 1);
    out.push_back(0); // not external
    number(out, coders.size());
    for (const Coder& coder: coders)
        put_coder(out, coder);
    if (coders.size() == 2) {
        number(out, 1); // the input of the second coder
        number(out, 0); // is the output of the first one
    }
    out.push_back(CodersUnpackSize);
    for (const std::uint64_t size: sizes)
        number(out, size);
    if (crc != nullptr) {
        out.push_back(Crc);
        out.push_back(1);
        little(out, *crc, 4);
    }
    out.push_back(End);
}

void put_bits(std::vector<std::uint8_t>& out, const Id id, const std::vector<bool>& bits)
{
    std::vector<std::uint8_t> bytes((bits.size() + 7) / 8, 0);

    for (std::size_t i = 0; i < bits.size(); i++)
        if (bits[i]) bytes[i / 8] |= static_cast<std::uint8_t>(0x80 >> (i % 8));
    out.push_back(id);
    number(out, bytes.size());
    out.insert(out.end(), bytes.begin(), bytes.end());
}

std::vector<std::uint8_t> utf16_names(const std::vector<xnote::transfer::File>& files)
{
    std::vector<std::uint8_t> out = {0}; // not external

    for (const xnote::transfer::File& file: files) {
        for (std::size_t i = 0; i < file.name.size();) {
            const std::uint8_t first = static_cast<std::uint8_t>(file.name[i++]);
            const int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
            std::uint32_t code = more == 0 ? first : first & (0x3F >> more);

            for (int k = 0; k < more && i < file.name.size(); k++)
                code = (code << 6) | (static_cast<std::uint8_t>(file.name[i++]) & 0x3F);
            if (code > 0xFFFF) {
                little(out, 0xD800 + ((code - 0x10000) >> 10), 2);
                little(out, 0xDC00 + ((code - 0x10000) & 0x3FF), 2);
            } else {
                little(out, code, 2);
            }
        }
        little(out, 0, 2);
    }
    return out;
}

// ---------------- Reading ---------------- //

struct Cursor {
    std::span<const std::uint8_t> bytes;
    std::size_t at = 0;

    std::uint8_t byte(void)
    {
        if (at >= bytes.size()) bad("truncated");
        return bytes[at++];
    }

    std::span<const std::uint8_t> take(const std::uint64_t size)
    {
        if (size > bytes.size() - at) bad("truncated");
        at += static_cast<std::size_t>(size);
        return bytes.subspan(at - static_cast<std::size_t>(size), static_cast<std::size_t>(size));
    }

    std::uint64_t number(void)
    {
        const std::uint8_t first = this->byte();
        std::uint64_t value = 0;
        std::uint8_t mask = 0x80;

        for (int i = 0; i < 8; i++, mask >>= 1) {
            if ((first & mask) == 0) return value | (static_cast<std::uint64_t>(first & (mask - 1)) << (8 * i));
            value |= static_cast<std::uint64_t>(this->byte()) << (8 * i);
        }
        return value;
    }

    std::uint64_t count(void)
    {
        const std::uint64_t value = this->number();

        if (value > COUNT_MAX) bad("too many items");
        return value;
    }

    std::uint64_t little(const int width)
    {
        std::uint64_t value = 0;

        for (int i = 0; i < width; i++)
            value |= static_cast<std::uint64_t>(this->byte()) << (8 * i);
        return value;
    }

    std::vector<bool> bits(const std::uint64_t n)
    {
        std::vector<bool> out;
        std::uint8_t current = 0;

        for (std::uint64_t i = 0; i < n; i++) {
            if (i % 8 == 0) current = this->byte();
            out.push_back((current & (0x80 >> (i % 8))) != 0);
        }
        return out;
    }

    std::vector<std::pair<bool, std::uint32_t>> digests(const std::uint64_t n)
    {
        const std::vector<bool> defined = this->byte() != 0 ? std::vector<bool>(n, true) : this->bits(n);
        std::vector<std::pair<bool, std::uint32_t>> out;

        for (std::uint64_t i = 0; i < n; i++)
            out.push_back({defined[i], defined[i] ? static_cast<std::uint32_t>(this->little(4)) : 0});
        return out;
    }

    void expect(const std::uint8_t id)
    {
        if (this->byte() != id) bad("unexpected property");
    }
};

const SecureBuffer& key_of(Keys& keys, const SecureBuffer& password, const std::span<const std::uint8_t> salt, const int cycles)
{
    for (const Key& one: keys.known)
        if (one.cycles == cycles && std::equal(one.salt.begin(), one.salt.end(), salt.begin(), salt.end())) return one.key;
    if (keys.known.size() >= KEYS_MAX) {
        keys.refused = true;
        throw ErrorException(ExternalCode::TransferUnsupported, "7z: too many keys");
    }
    keys.known.push_back({{salt.begin(), salt.end()}, cycles, derive(password, salt, cycles)});
    return keys.known.back().key;
}

FolderInfo read_folder(Cursor& in)
{
    FolderInfo folder;
    const std::uint64_t coders = in.count();

    if (coders == 0 || coders > 4) throw ErrorException(ExternalCode::TransferUnsupported, "7z: coder chain");
    for (std::uint64_t i = 0; i < coders; i++) {
        const std::uint8_t flags = in.byte();
        Coder coder;

        for (int k = 0; k < (flags & 0x0F); k++)
            coder.id = (coder.id << 8) | in.byte();
        if ((flags & 0x10) != 0 && (in.number() != 1 || in.number() != 1)) throw ErrorException(ExternalCode::TransferUnsupported, "7z: coder with several streams");
        if ((flags & 0x20) != 0) {
            const std::span<const std::uint8_t> props = in.take(in.count());

            coder.props.assign(props.begin(), props.end());
        }
        folder.encrypted = folder.encrypted || coder.id == AES_ID;
        folder.coders.push_back(std::move(coder));
    }
    for (std::uint64_t i = 1; i < coders; i++) {
        const std::uint64_t input = in.number();

        folder.binds.push_back({input, in.number()});
    }
    return folder;
}

StreamsInfo read_streams(Cursor& in)
{
    StreamsInfo info;
    std::uint8_t id = in.byte();

    if (id == Pack) {
        info.packPos = in.number();
        const std::uint64_t n = in.count();

        for (id = in.byte(); id != End; id = in.byte()) {
            if (id == Size) {
                for (std::uint64_t i = 0; i < n; i++)
                    info.packSizes.push_back(in.number());
            } else if (id == Crc) {
                (void)in.digests(n);
            } else {
                bad("pack info");
            }
        }
        id = in.byte();
    }
    if (id == Unpack) {
        in.expect(Folder);
        const std::uint64_t n = in.count();

        if (in.byte() != 0) throw ErrorException(ExternalCode::TransferUnsupported, "7z: external folders");
        for (std::uint64_t i = 0; i < n; i++)
            info.folders.push_back(read_folder(in));
        in.expect(CodersUnpackSize);
        for (FolderInfo& folder: info.folders)
            for (std::size_t i = 0; i < folder.coders.size(); i++)
                folder.sizes.push_back(in.number());
        for (id = in.byte(); id != End; id = in.byte()) {
            if (id != Crc) bad("unpack info");
            const std::vector<std::pair<bool, std::uint32_t>> crcs = in.digests(n);

            for (std::uint64_t i = 0; i < n; i++) {
                info.folders[i].hasCrc = crcs[i].first;
                info.folders[i].crc = crcs[i].second;
            }
        }
        id = in.byte();
    }
    bool sub = id == SubStreams;
    std::uint8_t next = sub ? in.byte() : static_cast<std::uint8_t>(End);

    if (next == NumUnpackStream) {
        std::uint64_t files = 0; // of every folder: a small header never announces more than COUNT_MAX

        for (FolderInfo& folder: info.folders) {
            folder.streams = in.count();
            files += folder.streams;
            if (files > COUNT_MAX) bad("too many items");
        }
        next = in.byte();
    }
    for (const FolderInfo& folder: info.folders) {
        const std::size_t last = folder.coders.size() - 1;
        std::uint64_t main = 0;
        std::uint64_t sum = 0;

        for (std::size_t i = 0; i <= last; i++) { // the output no other coder takes
            bool bound = false;

            for (const auto &[input, output]: folder.binds)
                bound = bound || output == i;
            if (!bound) main = folder.sizes[i];
        }
        for (std::uint64_t i = 1; i < folder.streams; i++) {
            if (next != Size) bad("file sizes");
            info.sizes.push_back(in.number());
            sum += info.sizes.back();
        }
        if (folder.streams > 0) {
            if (sum > main) bad("file sizes");
            info.sizes.push_back(main - sum);
        }
    }
    if (next == Size) next = in.byte();
    std::uint64_t unknown = 0;

    for (const FolderInfo& folder: info.folders)
        unknown += folder.streams == 1 && folder.hasCrc ? 0 : folder.streams;
    std::vector<std::pair<bool, std::uint32_t>> digests;

    if (next == Crc) {
        digests = in.digests(unknown);
        next = in.byte();
    }
    std::size_t used = 0;

    for (const FolderInfo& folder: info.folders) {
        if (folder.streams == 1 && folder.hasCrc) {
            info.crcs.push_back({true, folder.crc});
            continue;
        }
        for (std::uint64_t i = 0; i < folder.streams; i++, used++)
            info.crcs.push_back(used < digests.size() ? digests[used] : std::pair<bool, std::uint32_t>{false, 0});
    }
    if (next != End) bad("substreams");
    if (sub) id = in.byte();
    if (id != End) bad("streams info");
    return info;
}

SecureBuffer decompress(const Coder& coder, const std::span<const std::uint8_t> in, const std::uint64_t size)
{
    lzma_filter filters[2] = {{coder.id == LZMA2_ID ? LZMA_FILTER_LZMA2 : LZMA_FILTER_LZMA1, nullptr}, {LZMA_VLI_UNKNOWN, nullptr}};
    lzma_stream stream = LZMA_STREAM_INIT;
    SecureBuffer out(static_cast<std::size_t>(size));

    if (lzma_properties_decode(filters, nullptr, coder.props.data(), coder.props.size()) != LZMA_OK) bad("compression properties");
    const lzma_ret started = lzma_raw_decoder(&stream, filters);

    std::free(filters[0].options); // allocated by lzma_properties_decode, the decoder keeps a copy
    if (started != LZMA_OK) bad("compression properties");
    stream.next_in = in.data();
    stream.avail_in = in.size();
    stream.next_out = out.data();
    stream.avail_out = out.size();
    lzma_ret result = LZMA_OK;

    while (result == LZMA_OK && stream.avail_out > 0)
        result = lzma_code(&stream, LZMA_RUN);
    const bool complete = stream.avail_out == 0;

    lzma_end(&stream);
    if (!complete) bad("compressed data");
    return out;
}

// The content of one folder from its packed bytes
SecureBuffer unfold(const FolderInfo& folder, const std::span<const std::uint8_t> packed, const SecureBuffer* password, Keys& keys)
{
    SecureBuffer data = SecureBuffer::from(packed);
    std::size_t at = 0; // the coder whose input is bound to nothing takes the packed stream

    for (std::size_t i = 0; i < folder.coders.size(); i++) {
        bool bound = false;

        for (const auto &[input, output]: folder.binds)
            bound = bound || input == i;
        if (!bound) at = i;
    }
    for (std::size_t step = 0; step < folder.coders.size(); step++) {
        const Coder& coder = folder.coders.at(at);
        const std::uint64_t size = folder.sizes.at(at);

        if (size > UNPACK_MAX) bad("too large once opened");
        if (coder.id == AES_ID) {
            if (password == nullptr || password->empty()) throw ErrorException(ExternalCode::TransferPasswordRequired);
            Cursor props = {coder.props, 0};
            const std::uint8_t first = props.byte();
            const std::uint8_t second = (first & 0xC0) != 0 ? props.byte() : 0;
            const std::span<const std::uint8_t> salt = props.take(((first >> 7) & 1) + (second >> 4));
            const std::span<const std::uint8_t> vector = props.take(((first >> 6) & 1) + (second & 0x0F));
            std::array<std::uint8_t, 16> iv = {};

            if ((first & 0x3F) > CYCLES_MAX || vector.size() > iv.size()) throw ErrorException(ExternalCode::TransferUnsupported, "7z: key parameters");
            std::copy(vector.begin(), vector.end(), iv.begin());
            data = aes(key_of(keys, *password, salt, first & 0x3F), iv, data.span(), false);
            if (data.size() < size) bad("encrypted data");
            data.resize(static_cast<std::size_t>(size));
        } else if (coder.id == LZMA2_ID || coder.id == LZMA1_ID) {
            data = decompress(coder, data.span(), size);
        } else if (coder.id == 0) {
            if (data.size() < size) bad("stored data");
            data.resize(static_cast<std::size_t>(size));
        } else {
            throw ErrorException(ExternalCode::TransferUnsupported, "7z: compression method");
        }
        for (const auto &[input, output]: folder.binds)
            if (output == at) {
                at = static_cast<std::size_t>(input);
                break;
            }
    }
    if (folder.hasCrc && crc_of(data.span()) != folder.crc) bad("checksum");
    return data;
}

// The contents of every folder, a failure of an encrypted one being a wrong password
std::vector<SecureBuffer> unfold_all(const StreamsInfo& info, const std::span<const std::uint8_t> body, const SecureBuffer* password)
{
    std::vector<SecureBuffer> out;
    Keys keys;
    std::uint64_t at = info.packPos;
    std::uint64_t total = 0;

    if (info.packSizes.size() != info.folders.size()) throw ErrorException(ExternalCode::TransferUnsupported, "7z: several packed streams per folder");
    for (std::size_t i = 0; i < info.folders.size(); i++) {
        if (at > body.size() || info.packSizes[i] > body.size() - at) bad("truncated");
        try {
            out.push_back(unfold(info.folders[i], body.subspan(static_cast<std::size_t>(at), static_cast<std::size_t>(info.packSizes[i])), password, keys));
        } catch (const utils::exception::IException&) {
            if (!keys.refused && info.folders[i].encrypted && password != nullptr && !password->empty()) throw ErrorException(ExternalCode::TransferWrongPassword, "7z: the content could not be opened");
            throw;
        }
        total += out.back().size();
        if (total > UNPACK_MAX) bad("too large once opened");
        at += info.packSizes[i];
    }
    return out;
}
} // namespace

SecureBuffer xnote::transfer::container::sevenzip::write(const std::vector<xnote::transfer::File>& files, const int level, const SecureBuffer* password)
{
    const bool sealed = password != nullptr && !password->empty();
    SecureBuffer content;
    SecureBuffer packed;
    std::vector<std::uint8_t> header = {Header};
    std::vector<bool> empty;
    std::vector<const xnote::transfer::File*> kept;

    for (const xnote::transfer::File& file: files) {
        empty.push_back(file.bytes.empty());
        if (file.bytes.empty()) continue;
        kept.push_back(&file);
        content.append(file.bytes.span());
    }
    if (!kept.empty()) {
        lzma_options_lzma options;
        lzma_filter filters[2] = {{LZMA_FILTER_LZMA2, &options}, {LZMA_VLI_UNKNOWN, nullptr}};
        std::vector<Coder> coders;
        std::vector<std::uint64_t> sizes;
        Coder lzma2 = {LZMA2_ID, {0}};
        std::size_t written = 0;

        if (lzma_lzma_preset(&options, static_cast<std::uint32_t>(level < 0 ? 0 : level > 9 ? 9 : level))) throw ErrorException(ExternalCode::TransferFailure, "LZMA2 preset");
        packed.resize(content.size() + content.size() / 8 + 65536);
        if (lzma_properties_encode(filters, lzma2.props.data()) != LZMA_OK || lzma_raw_buffer_encode(filters, nullptr, content.data(), content.size(), packed.data(), &written, packed.size()) != LZMA_OK)
            throw ErrorException(ExternalCode::TransferFailure, "LZMA2");
        packed.resize(written);
        if (sealed) {
            coders.push_back(seal_with(packed, *password));
            sizes.push_back(written);
        }
        coders.push_back(std::move(lzma2));
        sizes.push_back(content.size());
        header.push_back(Streams);
        put_streams(header, 0, packed.size(), coders, sizes, nullptr);
        header.push_back(SubStreams);
        header.push_back(NumUnpackStream);
        number(header, kept.size());
        if (kept.size() > 1) {
            header.push_back(Size);
            for (std::size_t i = 0; i + 1 < kept.size(); i++)
                number(header, kept[i]->bytes.size());
        }
        header.push_back(Crc);
        header.push_back(1);
        for (const xnote::transfer::File* file: kept)
            little(header, crc_of(file->bytes.span()), 4);
        header.push_back(End);
        header.push_back(End);
    }
    header.push_back(Files);
    number(header, files.size());
    if (kept.size() != files.size()) {
        put_bits(header, EmptyStream, empty);
        put_bits(header, EmptyFile, std::vector<bool>(files.size() - kept.size(), true));
    }
    const std::vector<std::uint8_t> names = utf16_names(files);

    header.push_back(Name);
    number(header, names.size());
    header.insert(header.end(), names.begin(), names.end());
    header.push_back(End);
    header.push_back(End);
    if (sealed) { // the header is encrypted too: the names are not readable without the password
        SecureBuffer hidden = SecureBuffer::from(header);
        const std::uint64_t plain = hidden.size();
        const std::uint32_t crc = crc_of(header);
        const Coder coder = seal_with(hidden, *password);

        header = {EncodedHeader};
        put_streams(header, packed.size(), hidden.size(), {coder}, {plain}, &crc);
        header.push_back(End);
        packed.append(hidden.span());
    }
    std::vector<std::uint8_t> start;
    std::vector<std::uint8_t> first(SIGNATURE.begin(), SIGNATURE.end());

    little(start, packed.size(), 8);
    little(start, header.size(), 8);
    little(start, crc_of(header), 4);
    first.push_back(0);
    first.push_back(4);
    little(first, crc_of(start), 4);
    first.insert(first.end(), start.begin(), start.end());
    SecureBuffer out = SecureBuffer::from(first);

    out.append(packed.span());
    out.append(header);
    return out;
}

std::vector<xnote::transfer::File> xnote::transfer::container::sevenzip::read(const std::span<const std::uint8_t> bytes, const SecureBuffer* password)
{
    Cursor signature = {bytes, 0};
    std::vector<xnote::transfer::File> files;

    if (bytes.size() < 32 || !std::equal(SIGNATURE.begin(), SIGNATURE.end(), bytes.begin())) bad("signature");
    (void)signature.take(8);
    const std::uint64_t startCrc = signature.little(4);
    const std::span<const std::uint8_t> start = bytes.subspan(12, 20);
    const std::uint64_t offset = signature.little(8);
    const std::uint64_t size = signature.little(8);
    const std::uint64_t crc = signature.little(4);
    const std::span<const std::uint8_t> body = bytes.subspan(32);

    if (crc_of(start) != startCrc || offset > body.size() || size > body.size() - offset) bad("start header");
    if (size == 0) return files;
    const std::span<const std::uint8_t> next = body.subspan(static_cast<std::size_t>(offset), static_cast<std::size_t>(size));

    if (crc_of(next) != crc) bad("header checksum");
    SecureBuffer decoded;
    Cursor in = {next, 0};
    std::uint8_t id = in.byte();

    if (id == EncodedHeader) {
        const StreamsInfo packedHeader = read_streams(in);

        for (const FolderInfo& folder: packedHeader.folders)
            for (const std::uint64_t unfolded: folder.sizes)
                if (unfolded > HEADER_MAX || packedHeader.folders.size() != 1) bad("encoded header");
        std::vector<SecureBuffer> parts = unfold_all(packedHeader, body, password);

        if (parts.size() != 1) bad("encoded header");
        decoded = std::move(parts.front());
        in = {decoded.span(), 0};
        id = in.byte();
    }
    if (id != Header) throw ErrorException(ExternalCode::TransferUnsupported, "7z: header");
    StreamsInfo info;

    id = in.byte();
    if (id == Streams) {
        info = read_streams(in);
        id = in.byte();
    }
    if (id != Files) return files;
    const std::uint64_t count = in.count();
    std::vector<bool> empty(count, false);
    std::vector<bool> isFile;
    std::vector<std::string> names;

    for (id = in.byte(); id != End; id = in.byte()) {
        Cursor property = {in.take(in.number()), 0};

        if (id == EmptyStream) {
            empty = property.bits(count);
        } else if (id == EmptyFile) {
            std::uint64_t n = 0;

            for (const bool bit: empty)
                n += bit ? 1 : 0;
            isFile = property.bits(n);
        } else if (id == Name) {
            if (property.byte() != 0) bad("external names");
            std::string name;
            std::uint32_t high = 0;

            while (names.size() < count) {
                std::uint32_t code = static_cast<std::uint32_t>(property.little(2));

                if (code == 0) {
                    names.push_back(name);
                    name.clear();
                    continue;
                }
                if (code >= 0xD800 && code < 0xDC00) {
                    high = code;
                    continue;
                }
                if (code >= 0xDC00 && code < 0xE000 && high != 0) code = 0x10000 + ((high - 0xD800) << 10) + (code - 0xDC00);
                high = 0;
                if (code < 0x80) {
                    name += static_cast<char>(code);
                    continue;
                }
                const int more = code < 0x800 ? 1 : code < 0x10000 ? 2 : 3;

                name += static_cast<char>((0xFF00 >> (more + 1)) | (code >> (6 * more)));
                for (int k = more - 1; k >= 0; k--)
                    name += static_cast<char>(0x80 | ((code >> (6 * k)) & 0x3F));
            }
        }
    }
    if (names.size() != count) bad("file names");
    const std::vector<SecureBuffer> parts = unfold_all(info, body, password);
    std::size_t folder = 0;
    std::uint64_t inside = 0; // files already taken from the folder
    std::uint64_t at = 0;
    std::size_t stream = 0;
    std::size_t hollow = 0;

    for (std::uint64_t i = 0; i < count; i++) {
        xnote::transfer::File file = {names[i], {}};

        if (!xnote::transfer::container::safeName(file.name)) bad("unsafe entry name");
        if (empty[i]) {
            const bool keep = hollow < isFile.size() && isFile[hollow]; // else a folder

            hollow++;
            if (keep) files.push_back(std::move(file));
            continue;
        }
        while (folder < info.folders.size() && inside >= info.folders[folder].streams) {
            folder++;
            inside = 0;
            at = 0;
        }
        if (folder >= parts.size() || stream >= info.sizes.size() || info.sizes[stream] > parts[folder].size() - at) bad("file list");
        file.bytes = SecureBuffer::from(parts[folder].span().subspan(static_cast<std::size_t>(at), static_cast<std::size_t>(info.sizes[stream])));
        if (info.crcs.at(stream).first && crc_of(file.bytes.span()) != info.crcs[stream].second) {
            if (info.folders[folder].encrypted) throw ErrorException(ExternalCode::TransferWrongPassword, "7z: checksum");
            bad("checksum");
        }
        at += info.sizes[stream];
        stream++;
        inside++;
        files.push_back(std::move(file));
    }
    return files;
}
