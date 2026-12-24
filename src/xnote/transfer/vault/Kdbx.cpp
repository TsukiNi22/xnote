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
##  @file Kdbx.cpp

File Description:
##  KeePass KDBX 4 reader and writer
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/vault/Kdbx.hpp"
#include "xnote/crypto/SecureMemory.hpp" // xnote::crypto::memory::wipe
#include "xnote/crypto/Random.hpp"       // xnote::crypto::random
#include <openssl/core_names.h>          // OSSL_KDF_PARAM_*
#include <openssl/crypto.h>              // CRYPTO_memcmp
#include <openssl/params.h>              // OSSL_PARAM
#include <openssl/hmac.h>                // HMAC
#include <openssl/evp.h>                 // EVP_CIPHER_CTX, EVP_Digest
#include <openssl/kdf.h>                 // EVP_KDF
#include <pugixml.hpp>                   // pugi::xml_document
#define _Exception
#include <algorithm>                     // std::equal
#include <cstdlib>                       // std::malloc, std::free
#include <cstring>                       // std::memcpy
#include <zlib.h>                        // inflate, deflate
#include <memory>                        // std::unique_ptr
#include <array>                         // std::array
#include <map>                           // std::map

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::transfer::vault::Field;
using xnote::transfer::vault::Item;
using xnote::crypto::SecureBuffer;

// The layout from the public KeePass documentation: clear header, SHA-256 and HMAC of the header, HMAC-SHA256 block
// stream over the cipher text of the gzip of (inner header, XML); protected values are XORed with one ChaCha20 stream
namespace {
using Bytes = std::span<const std::uint8_t>;
using Uuid = std::array<std::uint8_t, 16>;

constexpr std::array<std::uint8_t, 12> MAGIC = {0x03, 0xD9, 0xA2, 0x9A, 0x67, 0xFB, 0x4B, 0xB5, 0x01, 0x00, 0x04, 0x00}; // signatures, version 4.1
constexpr Uuid AES_CIPHER = {0x31, 0xC1, 0xF2, 0xE6, 0xBF, 0x71, 0x43, 0x50, 0xBE, 0x58, 0x05, 0x21, 0x6A, 0xFC, 0x5A, 0xFF};
constexpr Uuid CHACHA_CIPHER = {0xD6, 0x03, 0x8A, 0x2B, 0x8B, 0x6F, 0x4C, 0xB5, 0xA5, 0x24, 0x33, 0x9A, 0x31, 0xDB, 0xB5, 0x9A};
constexpr Uuid AES_KDF = {0xC9, 0xD9, 0xF3, 0x9A, 0x62, 0x8A, 0x44, 0x60, 0xBF, 0x74, 0x0D, 0x08, 0xC1, 0x8A, 0x4F, 0xEA};
constexpr Uuid AES_KDF4 = {0x7C, 0x02, 0xBB, 0x82, 0x79, 0xA7, 0x4A, 0xC0, 0x92, 0x7D, 0x11, 0x4A, 0x00, 0x64, 0x82, 0x38};
constexpr Uuid ARGON2D = {0xEF, 0x63, 0x6D, 0xDF, 0x8C, 0x29, 0x44, 0x4B, 0x91, 0xF7, 0xA9, 0xA4, 0x03, 0xE3, 0x0A, 0x0C};
constexpr Uuid ARGON2ID = {0x9E, 0x29, 0x8B, 0x19, 0x56, 0xDB, 0x47, 0x73, 0xB2, 0x3D, 0xFC, 0x3E, 0xC6, 0xF0, 0xA1, 0xE6};
constexpr std::uint64_t MEMORY_MAX = 4ULL << 30; // bytes of Argon2 a file may ask for
constexpr std::uint64_t ROUNDS_MAX = 200000000; // AES-KDF
constexpr std::uint64_t WORK_MAX = 128ULL << 30; // bytes times passes of Argon2: minutes, not hours
constexpr std::size_t PLAIN_MAX = 512U << 20; // bytes once decompressed
constexpr std::size_t BLOCK = 1U << 20;

[[noreturn]] void bad(const char* what)    {throw ErrorException(ExternalCode::TransferInvalidFile, std::string("KDBX: ") + what);}
[[noreturn]] void failed(const char* what) {throw ErrorException(ExternalCode::TransferFailure, std::string("KDBX: ") + what);}

struct Cursor {
    Bytes bytes;
    std::size_t at = 0;

    Bytes take(const std::size_t size)
    {
        if (size > bytes.size() - at) bad("truncated");
        at += size;
        return bytes.subspan(at - size, size);
    }

    std::uint64_t little(const std::size_t width)
    {
        const Bytes raw = this->take(width);
        std::uint64_t value = 0;

        for (std::size_t i = width; i > 0; i--)
            value = (value << 8) | raw[i - 1];
        return value;
    }
};

void little(std::vector<std::uint8_t>& out, std::uint64_t value, const int width)
{
    for (int i = 0; i < width; i++, value >>= 8)
        out.push_back(static_cast<std::uint8_t>(value));
}

void field(std::vector<std::uint8_t>& out, const std::uint8_t id, const Bytes data)
{
    out.push_back(id);
    little(out, data.size(), 4);
    out.insert(out.end(), data.begin(), data.end());
}

// ---------------- Crypto ---------------- //

SecureBuffer digest(const EVP_MD* kind, const std::initializer_list<Bytes> parts)
{
    const std::unique_ptr<EVP_MD_CTX, void (*)(EVP_MD_CTX*)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    SecureBuffer out(static_cast<std::size_t>(EVP_MD_get_size(kind)));

    if (ctx == nullptr || EVP_DigestInit_ex(ctx.get(), kind, nullptr) != 1) failed("digest");
    for (const Bytes part: parts)
        if (EVP_DigestUpdate(ctx.get(), part.data(), part.size()) != 1) failed("digest");
    if (EVP_DigestFinal_ex(ctx.get(), out.data(), nullptr) != 1) failed("digest");
    return out;
}

std::array<std::uint8_t, 32> mac(const SecureBuffer& key, const Bytes data)
{
    std::array<std::uint8_t, 32> out = {};

    if (HMAC(EVP_sha256(), key.data(), static_cast<int>(key.size()), data.data(), data.size(), out.data(), nullptr) == nullptr) failed("HMAC");
    return out;
}

SecureBuffer block_key(const SecureBuffer& base, const std::uint64_t index)
{
    std::vector<std::uint8_t> number;

    little(number, index, 8);
    return digest(EVP_sha512(), {number, base.span()});
}

std::array<std::uint8_t, 32> block_mac(const SecureBuffer& base, const std::uint64_t index, const Bytes data)
{
    std::vector<std::uint8_t> message;

    little(message, index, 8);
    little(message, data.size(), 4);
    message.insert(message.end(), data.begin(), data.end());
    return mac(block_key(base, index), message);
}

SecureBuffer cipher(const EVP_CIPHER* kind, const SecureBuffer& key, const std::uint8_t* iv, const Bytes in, const bool encrypt)
{
    const std::unique_ptr<EVP_CIPHER_CTX, void (*)(EVP_CIPHER_CTX*)> ctx(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    SecureBuffer out(in.size() + 32);
    int done = 0;
    int last = 0;

    if (ctx == nullptr || in.size() > 0x7FFF0000 || EVP_CipherInit_ex(ctx.get(), kind, nullptr, key.data(), iv, encrypt ? 1 : 0) != 1
        || EVP_CipherUpdate(ctx.get(), out.data(), &done, in.data(), static_cast<int>(in.size())) != 1 || EVP_CipherFinal_ex(ctx.get(), out.data() + done, &last) != 1) failed("cipher");
    out.resize(static_cast<std::size_t>(done + last));
    return out;
}

SecureBuffer argon2(const char* name, const SecureBuffer& input, const Bytes salt, std::uint32_t iterations, std::uint32_t memory, std::uint32_t lanes, std::uint32_t version)
{
    const std::unique_ptr<EVP_KDF, void (*)(EVP_KDF*)> kdf(EVP_KDF_fetch(nullptr, name, nullptr), EVP_KDF_free);
    const std::unique_ptr<EVP_KDF_CTX, void (*)(EVP_KDF_CTX*)> ctx(kdf == nullptr ? nullptr : EVP_KDF_CTX_new(kdf.get()), EVP_KDF_CTX_free);
    SecureBuffer out(32);
    std::uint32_t threads = 1;
    const OSSL_PARAM params[] = {
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_PASSWORD, const_cast<std::uint8_t*>(input.data()), input.size()),
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_SALT, const_cast<std::uint8_t*>(salt.data()), salt.size()),
        OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ITER, &iterations),
        OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ARGON2_MEMCOST, &memory),
        OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ARGON2_LANES, &lanes),
        OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_THREADS, &threads),
        OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ARGON2_VERSION, &version),
        OSSL_PARAM_construct_end()};

    if (ctx == nullptr || EVP_KDF_derive(ctx.get(), out.data(), out.size(), params) != 1) failed("Argon2");
    return out;
}

// The variant dictionary of the KDF parameters: name -> raw value
std::map<std::string, Bytes> dictionary(const Bytes data)
{
    std::map<std::string, Bytes> out;
    Cursor in = {data, 0};

    if ((in.little(2) >> 8) != 1) bad("KDF parameters version");
    for (std::uint8_t type = in.take(1)[0]; type != 0; type = in.take(1)[0]) {
        const Bytes name = in.take(static_cast<std::size_t>(in.little(4)));

        out[std::string(name.begin(), name.end())] = in.take(static_cast<std::size_t>(in.little(4)));
    }
    return out;
}

std::uint64_t value_of(const std::map<std::string, Bytes>& params, const char* name)
{
    const auto found = params.find(name);

    if (found == params.end() || found->second.size() > 8) bad("KDF parameters");
    Cursor in = {found->second, 0};

    return in.little(found->second.size());
}

// The KDF of the header on the composite key of the password
SecureBuffer transform(const std::map<std::string, Bytes>& params, const SecureBuffer& password)
{
    const SecureBuffer hashed = digest(EVP_sha256(), {password.span()});
    SecureBuffer composite = digest(EVP_sha256(), {hashed.span()});
    const Bytes id = params.contains("$UUID") ? params.at("$UUID") : Bytes();
    const Bytes salt = params.contains("S") ? params.at("S") : Bytes();
    const auto is = [&id](const Uuid& uuid) -> bool {return id.size() == uuid.size() && std::equal(id.begin(), id.end(), uuid.begin());};

    if (is(AES_KDF) || is(AES_KDF4)) {
        const std::uint64_t rounds = value_of(params, "R");
        const std::unique_ptr<EVP_CIPHER_CTX, void (*)(EVP_CIPHER_CTX*)> ctx(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
        int done = 0;

        if (rounds > ROUNDS_MAX || salt.size() != 32) bad("KDF parameters");
        if (ctx == nullptr || EVP_EncryptInit_ex(ctx.get(), EVP_aes_256_ecb(), nullptr, salt.data(), nullptr) != 1) failed("AES-KDF");
        EVP_CIPHER_CTX_set_padding(ctx.get(), 0);
        for (std::uint64_t i = 0; i < rounds; i++)
            if (EVP_EncryptUpdate(ctx.get(), composite.data(), &done, composite.data(), 32) != 1) failed("AES-KDF");
        return digest(EVP_sha256(), {composite.span()});
    }
    if (!is(ARGON2D) && !is(ARGON2ID)) throw ErrorException(ExternalCode::TransferUnsupported, "KDBX: key derivation");
    const std::uint64_t memory = value_of(params, "M");
    const std::uint64_t iterations = value_of(params, "I");
    const std::uint64_t lanes = value_of(params, "P");

    if (memory > MEMORY_MAX || memory < 8192 || iterations == 0 || iterations > 1000 || iterations > WORK_MAX / memory || lanes == 0 || lanes > 64 || salt.size() < 8) bad("KDF parameters");
    return argon2(is(ARGON2D) ? "ARGON2D" : "ARGON2ID", composite, salt, static_cast<std::uint32_t>(iterations), static_cast<std::uint32_t>(memory / 1024), static_cast<std::uint32_t>(lanes),
        static_cast<std::uint32_t>(value_of(params, "V")));
}

// The keystream of the protected values, taken in document order
class Stream {
    private:
        std::unique_ptr<EVP_CIPHER_CTX, void (*)(EVP_CIPHER_CTX*)> _ctx{EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free};

    public:
        void apply(SecureBuffer& bytes)
        {
            int done = 0;

            if (!bytes.empty() && EVP_CipherUpdate(this->_ctx.get(), bytes.data(), &done, bytes.data(), static_cast<int>(bytes.size())) != 1) failed("ChaCha20");
        }

        explicit Stream(const Bytes key)
        {
            const SecureBuffer hashed = digest(EVP_sha512(), {key});
            std::array<std::uint8_t, 16> iv = {}; // counter 0, then the 12 byte nonce

            std::memcpy(iv.data() + 4, hashed.data() + 32, 12);
            if (this->_ctx == nullptr || EVP_CipherInit_ex(this->_ctx.get(), EVP_chacha20(), nullptr, hashed.data(), iv.data(), 1) != 1) failed("ChaCha20");
        }
};

// ---------------- Compression, XML ---------------- //

SecureBuffer gzip(const Bytes in, const bool compress)
{
    z_stream stream = {};
    SecureBuffer out;
    std::array<std::uint8_t, 65536> piece;
    int result = Z_OK;

    if ((compress ? deflateInit2(&stream, 6, Z_DEFLATED, 31, 8, Z_DEFAULT_STRATEGY) : inflateInit2(&stream, 31)) != Z_OK) failed("gzip");
    stream.next_in = const_cast<Bytef*>(in.data());
    stream.avail_in = static_cast<uInt>(in.size());
    while (result == Z_OK && out.size() <= PLAIN_MAX) {
        stream.next_out = piece.data();
        stream.avail_out = static_cast<uInt>(piece.size());
        result = compress ? deflate(&stream, Z_FINISH) : inflate(&stream, Z_NO_FLUSH);
        if (result == Z_OK || result == Z_STREAM_END) out.append({piece.data(), piece.size() - stream.avail_out});
    }
    compress ? deflateEnd(&stream) : inflateEnd(&stream);
    xnote::crypto::memory::wipe(piece.data(), piece.size());
    if (result != Z_STREAM_END) bad("compressed data");
    return out;
}

// The memory of pugixml holds the values in clear: zeroed before it is freed
void* xml_allocate(const std::size_t size)
{
    std::size_t* block = static_cast<std::size_t*>(std::malloc(size + 16));

    if (block == nullptr) return nullptr;
    block[0] = size;
    return block + 2;
}

void xml_free(void* pointer)
{
    if (pointer == nullptr) return;
    std::size_t* block = static_cast<std::size_t*>(pointer) - 2;

    xnote::crypto::memory::wipe(reinterpret_cast<std::uint8_t*>(pointer), block[0]);
    std::free(block);
}

void use_wiping_memory(void)
{
    static const bool done = (pugi::set_memory_management_functions(xml_allocate, xml_free), true);

    (void)done;
}

std::string base64(const Bytes bytes)
{
    std::string out(((bytes.size() + 2) / 3) * 4 + 1, '\0');

    out.resize(static_cast<std::size_t>(EVP_EncodeBlock(reinterpret_cast<unsigned char*>(out.data()), bytes.data(), static_cast<int>(bytes.size()))));
    return out;
}

SecureBuffer unbase64(const std::string_view text)
{
    SecureBuffer out((text.size() / 4) * 3 + 3);
    std::size_t size = 0;

    if (!text.empty()) {
        const int got = EVP_DecodeBlock(out.data(), reinterpret_cast<const unsigned char*>(text.data()), static_cast<int>(text.size()));

        if (got < 0 || text.size() % 4 != 0) bad("base64");
        size = static_cast<std::size_t>(got) - (text.ends_with("==") ? 2 : text.ends_with('=') ? 1 : 0);
    }
    out.resize(size);
    return out;
}

// Every protected value, in document order (history included): the keystream follows it
void reveal(pugi::xml_node node, Stream& stream)
{
    for (pugi::xml_node child: node.children()) {
        if (std::string_view(child.name()) == "Value" && std::string_view(child.attribute("Protected").value()) == "True") {
            SecureBuffer value = unbase64(child.text().get());

            stream.apply(value);
            child.text().set(reinterpret_cast<const char*>(value.data()), value.size());
        }
        reveal(child, stream);
    }
}

void read_group(const pugi::xml_node group, const std::string& folder, const std::string_view bin, std::vector<Item>& items, const int depth)
{
    if (depth > 32) bad("groups nested too deep");
    for (const pugi::xml_node entry: group.children("Entry")) {
        Item item;

        item.folder = folder;
        for (const pugi::xml_node string: entry.children("String")) {
            const std::string_view key = string.child("Key").text().get();
            const pugi::xml_node value = string.child("Value");
            const std::string text = value.text().get();
            const bool secret = std::string_view(value.attribute("Protected").value()) == "True";

            if (key == "Title") item.title = text;
            else if (key == "UserName") item.user = text;
            else if (key == "Password") item.password = text;
            else if (key == "URL") item.url = text;
            else if (key == "Notes") item.notes = text;
            else if (key == "otp" || key == "TimeOtp-Secret-Base32") item.totp = xnote::transfer::vault::totpSeed(text);
            else if (!text.empty()) item.fields.push_back({std::string(key), text, secret});
        }
        const std::string tags = entry.child("Tags").text().get();

        for (std::size_t start = 0; start < tags.size();) {
            const std::size_t end = std::min(tags.find_first_of(";,", start), tags.size());

            if (end > start) item.tags.push_back(tags.substr(start, end - start));
            start = end + 1;
        }
        items.push_back(std::move(item));
    }
    for (const pugi::xml_node child: group.children("Group")) {
        const std::string name = child.child("Name").text().get();

        if (!bin.empty() && bin == child.child("UUID").text().get()) continue; // the recycle bin
        read_group(child, folder.empty() ? name : folder + "/" + name, bin, items, depth + 1);
    }
}

struct XmlText: pugi::xml_writer {
    SecureBuffer out;

    void write(const void* data, const std::size_t size) override {out.append({static_cast<const std::uint8_t*>(data), size});}
};

pugi::xml_node add_group(pugi::xml_node parent, const std::string& name)
{
    pugi::xml_node group = parent.append_child("Group");

    group.append_child("UUID").text().set(base64(xnote::crypto::random::bytes(16)).c_str());
    group.append_child("Name").text().set(name.c_str());
    return group;
}

void add_string(pugi::xml_node entry, const char* key, const std::string& value, Stream* stream)
{
    pugi::xml_node string = entry.append_child("String");

    string.append_child("Key").text().set(key);
    pugi::xml_node node = string.append_child("Value");

    if (stream == nullptr) {
        node.text().set(value.c_str());
        return;
    }
    SecureBuffer bytes = SecureBuffer::from(xnote::transfer::bytesOf(value));

    stream->apply(bytes);
    node.append_attribute("Protected") = "True";
    node.text().set(base64(bytes.span()).c_str());
}

// ---------------- Database reading ---------------- //

// The HMAC block stream of the cipher text, each block checked before it is taken
std::vector<std::uint8_t> read_blocks(Cursor& in, const SecureBuffer& base)
{
    std::vector<std::uint8_t> sealed;

    for (std::uint64_t index = 0;; index++) {
        const Bytes expected = in.take(32);
        const Bytes data = in.take(static_cast<std::size_t>(in.little(4)));

        if (CRYPTO_memcmp(block_mac(base, index, data).data(), expected.data(), 32) != 0) bad("block checksum");
        if (data.empty()) break;
        sealed.insert(sealed.end(), data.begin(), data.end());
    }
    return sealed;
}

// Decrypts with the cipher of the header, then decompresses when the header says so
SecureBuffer open_payload(std::map<std::uint8_t, Bytes>& header, const SecureBuffer& master, const Bytes sealed)
{
    const bool aes = std::equal(header[2].begin(), header[2].end(), AES_CIPHER.begin());
    std::array<std::uint8_t, 16> iv = {};

    if (!aes && !std::equal(header[2].begin(), header[2].end(), CHACHA_CIPHER.begin())) throw ErrorException(ExternalCode::TransferUnsupported, "KDBX: cipher");
    if (header[7].size() != (aes ? 16U : 12U)) bad("header");
    std::copy(header[7].begin(), header[7].end(), iv.begin() + (aes ? 0 : 4));
    SecureBuffer plain = cipher(aes ? EVP_aes_256_cbc() : EVP_chacha20(), master, iv.data(), sealed, false);

    if (header[3][0] == 1) plain = gzip(plain.span(), false);
    return plain;
}

// The inner header, inner being left at the XML: returns the key of the protected values
Bytes read_inner_header(Cursor& inner, std::vector<std::string>& warnings)
{
    Bytes key;
    std::uint64_t kind = 0;

    for (;;) {
        const std::uint8_t id = inner.take(1)[0];
        const Bytes data = inner.take(static_cast<std::size_t>(inner.little(4)));

        if (id == 0) break;
        if (id == 1 && data.size() == 4) kind = data[0];
        if (id == 2) key = data;
        if (id == 3 && warnings.empty()) warnings.push_back("the attachments of the database are not imported");
    }
    if (kind != 3) throw ErrorException(ExternalCode::TransferUnsupported, "KDBX: protected values stream");
    return key;
}

// ---------------- Database writing ---------------- //

void dictionary_entry(std::vector<std::uint8_t>& out, const std::uint8_t type, const std::string_view name, const Bytes value)
{
    out.push_back(type);
    little(out, name.size(), 4);
    out.insert(out.end(), name.begin(), name.end());
    little(out, value.size(), 4);
    out.insert(out.end(), value.begin(), value.end());
}

void dictionary_number(std::vector<std::uint8_t>& out, const std::uint8_t type, const std::string_view name, const std::uint64_t value, const int width)
{
    std::vector<std::uint8_t> bytes;

    little(bytes, value, width);
    dictionary_entry(out, type, name, bytes);
}

// The variant dictionary of the KDF parameters written by xnote (Argon2id)
std::vector<std::uint8_t> kdf_parameters(const Bytes salt)
{
    std::vector<std::uint8_t> params;

    little(params, 0x0100, 2);
    dictionary_entry(params, 0x42, "$UUID", ARGON2ID);
    dictionary_entry(params, 0x42, "S", salt);
    dictionary_number(params, 0x04, "P", 4, 4);
    dictionary_number(params, 0x05, "M", 64ULL << 20, 8);
    dictionary_number(params, 0x05, "I", 3, 8);
    dictionary_number(params, 0x04, "V", 0x13, 4);
    params.push_back(0);
    return params;
}

std::vector<std::uint8_t> outer_header(const Bytes seed, const Bytes iv, const Bytes params)
{
    std::vector<std::uint8_t> header(MAGIC.begin(), MAGIC.end());
    const std::array<std::uint8_t, 4> gzipped = {1, 0, 0, 0};
    const std::array<std::uint8_t, 4> end = {0x0D, 0x0A, 0x0D, 0x0A};

    field(header, 2, AES_CIPHER);
    field(header, 3, gzipped);
    field(header, 4, seed);
    field(header, 7, iv);
    field(header, 11, params);
    field(header, 0, end);
    return header;
}

void add_entry(pugi::xml_node group, const Item& item, Stream& stream)
{
    pugi::xml_node node = group.append_child("Entry");
    std::string tags;

    node.append_child("UUID").text().set(base64(xnote::crypto::random::bytes(16)).c_str());
    for (const std::string& tag: item.tags)
        tags += (tags.empty() ? "" : ";") + tag;
    node.append_child("Tags").text().set(tags.c_str());
    add_string(node, "Title", item.title, nullptr);
    add_string(node, "UserName", item.user, nullptr);
    add_string(node, "Password", item.password, &stream);
    add_string(node, "URL", item.url, nullptr);
    add_string(node, "Notes", item.notes, nullptr);
    if (!item.totp.empty()) add_string(node, "otp", "otpauth://totp/xnote?secret=" + item.totp, &stream);
    for (const Field& extra: item.fields)
        add_string(node, extra.label.c_str(), extra.value, extra.secret ? &stream : nullptr);
}

// The XML of the items, one group per folder
void fill_document(pugi::xml_document& document, const std::vector<Item>& items, const Bytes innerKey)
{
    pugi::xml_node file = document.append_child("KeePassFile");

    file.append_child("Meta").append_child("Generator").text().set("xnote");
    pugi::xml_node root = add_group(file.append_child("Root"), "xnote");
    std::map<std::string, pugi::xml_node> folders = {{"", root}};
    std::map<std::string, std::vector<const Item*>> byFolder;
    Stream stream(innerKey);

    for (const Item& item: items)
        byFolder[item.folder].push_back(&item);
    // "" sorts first: the root entries are written before the sub groups exist, so the keystream follows the document
    for (const auto &[folder, inside]: byFolder) {
        if (!folders.contains(folder)) folders[folder] = add_group(root, folder);
        for (const Item* item: inside)
            add_entry(folders[folder], *item, stream);
    }
}

// The gzip of the inner header followed by the XML
SecureBuffer pack_document(const std::vector<Item>& items, const Bytes innerKey)
{
    use_wiping_memory();
    pugi::xml_document document;

    fill_document(document, items, innerKey);
    XmlText xml;
    std::vector<std::uint8_t> inner;
    const std::array<std::uint8_t, 4> chacha = {3, 0, 0, 0};

    document.save(xml, "", pugi::format_raw, pugi::encoding_utf8);
    field(inner, 1, chacha);
    field(inner, 2, innerKey);
    field(inner, 0, {});
    SecureBuffer content = SecureBuffer::from(inner);

    content.append(xml.out.span());
    return gzip(content.span(), true);
}

// The file: header, its SHA-256 and HMAC, then the cipher text in HMAC blocks ended by an empty one
SecureBuffer assemble(const Bytes header, const SecureBuffer& sealed, const SecureBuffer& base)
{
    SecureBuffer out = SecureBuffer::from(header);
    const SecureBuffer hash = digest(EVP_sha256(), {header});
    std::uint64_t index = 0;

    out.append(hash.span());
    out.append(mac(block_key(base, ~0ULL), header));
    for (std::size_t at = 0;; index++) {
        const std::size_t size = std::min(BLOCK, sealed.size() - at);
        const Bytes data = sealed.span().subspan(at, size);
        std::vector<std::uint8_t> length;

        little(length, size, 4);
        out.append(block_mac(base, index, data));
        out.append(length);
        if (size == 0) break;
        out.append(data);
        at += size;
    }
    return out;
}
} // namespace

bool xnote::transfer::vault::kdbx::isKdbx(const Bytes bytes)
{
    if (bytes.size() <= MAGIC.size()) return false;
    return std::equal(MAGIC.begin(), MAGIC.begin() + 8, bytes.begin());
}

std::vector<Item> xnote::transfer::vault::kdbx::read(const Bytes bytes, const SecureBuffer* password, std::vector<std::string>& warnings)
{
    Cursor in = {bytes, 0};
    std::map<std::uint8_t, Bytes> header;

    if (!xnote::transfer::vault::kdbx::isKdbx(bytes)) bad("signature");
    (void)in.take(10);
    if (in.little(2) != 4) throw ErrorException(ExternalCode::TransferUnsupported, "KDBX: only version 4 (save the database with a recent KeePass or KeePassXC)");
    for (;;) {
        const std::uint8_t id = in.take(1)[0];
        const Bytes data = in.take(static_cast<std::size_t>(in.little(4)));

        if (id == 0) break;
        header[id] = data;
    }
    const Bytes clear = bytes.first(in.at);
    const Bytes hash = in.take(32);
    const Bytes tag = in.take(32);

    if (!std::equal(hash.begin(), hash.end(), digest(EVP_sha256(), {clear}).begin())) bad("header checksum");
    if (password == nullptr || password->empty()) throw ErrorException(ExternalCode::TransferPasswordRequired);
    if (header[2].size() != 16 || header[3].size() != 4 || header[4].size() != 32) bad("header");
    const SecureBuffer transformed = transform(dictionary(header[11]), *password);
    const SecureBuffer master = digest(EVP_sha256(), {header[4], transformed.span()});
    const std::uint8_t one = 1;
    const SecureBuffer base = digest(EVP_sha512(), {header[4], transformed.span(), Bytes(&one, 1)});

    if (CRYPTO_memcmp(mac(block_key(base, ~0ULL), clear).data(), tag.data(), 32) != 0) throw ErrorException(ExternalCode::TransferWrongPassword, "KDBX");
    const std::vector<std::uint8_t> sealed = read_blocks(in, base);
    const SecureBuffer plain = open_payload(header, master, sealed);
    Cursor inner = {plain.span(), 0};
    const Bytes key = read_inner_header(inner, warnings);

    use_wiping_memory();
    pugi::xml_document document;
    const Bytes xml = inner.bytes.subspan(inner.at);

    if (!document.load_buffer(xml.data(), xml.size(), pugi::parse_default | pugi::parse_ws_pcdata_single, pugi::encoding_utf8)) bad("XML");
    Stream stream(key);
    std::vector<Item> items;

    reveal(document, stream);
    const pugi::xml_node file = document.child("KeePassFile");

    read_group(file.child("Root").child("Group"), "", file.child("Meta").child("RecycleBinUUID").text().get(), items, 0); // the root group is not a folder
    return items;
}

SecureBuffer xnote::transfer::vault::kdbx::write(const std::vector<Item>& items, const SecureBuffer& password)
{
    const std::vector<std::uint8_t> seed = xnote::crypto::random::bytes(32);
    const std::vector<std::uint8_t> salt = xnote::crypto::random::bytes(32);
    const std::vector<std::uint8_t> iv = xnote::crypto::random::bytes(16);
    const std::vector<std::uint8_t> innerKey = xnote::crypto::random::bytes(64);

    if (password.empty()) throw ErrorException(ExternalCode::TransferPasswordRequired);
    const std::vector<std::uint8_t> params = kdf_parameters(salt);
    const std::vector<std::uint8_t> header = outer_header(seed, iv, params);
    const SecureBuffer transformed = transform(dictionary(params), password);
    const SecureBuffer master = digest(EVP_sha256(), {Bytes(seed), transformed.span()});
    const std::uint8_t one = 1;
    const SecureBuffer base = digest(EVP_sha512(), {Bytes(seed), transformed.span(), Bytes(&one, 1)});
    const SecureBuffer packed = pack_document(items, innerKey);
    const SecureBuffer sealed = cipher(EVP_aes_256_cbc(), master, iv.data(), packed.span(), true);

    return assemble(header, sealed, base);
}
