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
##  @file Ssh.cpp

File Description:
##  SSH keys in the OpenSSH format
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/vault/generator/Generator.hpp"
#include "xnote/vault/generator/Ssh.hpp"
#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/crypto/Random.hpp"
#include <openssl/core_names.h>
#include <bcrypt_pbkdf.h>
#include <openssl/evp.h>
#include <openssl/rsa.h>
#include <openssl/bn.h>
#include <functional>
#include <algorithm>
#include <memory>
#include <array>

#define XNOTE_SSH_BLOCK 16 // of aes256-ctr
#define XNOTE_SSH_SALT 16

namespace {

using Buffer = xnote::crypto::SecureBuffer;
using Bytes = std::span<const std::uint8_t>;
using PkeyPtr = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
using BnPtr = std::unique_ptr<BIGNUM, decltype(&BN_clear_free)>;

[[noreturn]] void failed(const std::string& what)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultCryptoFailure, what);
}

/* the wire types of RFC 4251 */
void put_u32(Buffer& out, const std::uint32_t value)
{
    const std::array<std::uint8_t, 4> bytes = {static_cast<std::uint8_t>(value >> 24), static_cast<std::uint8_t>(value >> 16), static_cast<std::uint8_t>(value >> 8), static_cast<std::uint8_t>(value)};

    out.append(bytes);
}

void put(Buffer& out, const Bytes bytes)
{
    put_u32(out, static_cast<std::uint32_t>(bytes.size()));
    out.append(bytes);
}

void put(Buffer& out, const std::string_view text)
{
    put(out, Bytes(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
}

// mpint: big endian, a zero byte before a high bit
void put_mpint(Buffer& out, const BIGNUM* value)
{
    Buffer bytes;

    bytes.resize(static_cast<std::size_t>(BN_num_bytes(value)) + 1);
    (void)BN_bn2bin(value, bytes.data() + 1);
    const std::size_t from = bytes.size() > 1 && (bytes[1] & 0x80) != 0 ? 0 : 1;

    put(out, Bytes(bytes.data() + from, bytes.size() - from));
}

BnPtr number(const EVP_PKEY* key, const char* name)
{
    BIGNUM* value = nullptr;

    if (EVP_PKEY_get_bn_param(key, name, &value) != 1) failed(name);
    return BnPtr(value, BN_clear_free);
}

// The public key blob (in the public line, the fingerprint and both parts of the file) and the private fields
void encode(const EVP_PKEY* key, const std::string_view type, Buffer& blob, Buffer& secret)
{
    put(blob, type);
    put(secret, type);
    if (type == "ssh-ed25519") {
        std::array<std::uint8_t, 32> pub{};
        Buffer pair;
        std::size_t size = pub.size();

        pair.resize(64);
        if (EVP_PKEY_get_raw_public_key(key, pub.data(), &size) != 1) failed("ed25519 public key");
        size = 32;
        if (EVP_PKEY_get_raw_private_key(key, pair.data(), &size) != 1) failed("ed25519 private key");
        std::copy(pub.begin(), pub.end(), pair.data() + 32);
        put(blob, pub);
        put(secret, pub);
        put(secret, pair.span());
    } else if (type == "ssh-rsa") {
        const BnPtr n = number(key, OSSL_PKEY_PARAM_RSA_N);
        const BnPtr e = number(key, OSSL_PKEY_PARAM_RSA_E);

        put_mpint(blob, e.get());
        put_mpint(blob, n.get());
        put_mpint(secret, n.get());
        put_mpint(secret, e.get());
        put_mpint(secret, number(key, OSSL_PKEY_PARAM_RSA_D).get());
        put_mpint(secret, number(key, OSSL_PKEY_PARAM_RSA_COEFFICIENT1).get()); // iqmp
        put_mpint(secret, number(key, OSSL_PKEY_PARAM_RSA_FACTOR1).get());
        put_mpint(secret, number(key, OSSL_PKEY_PARAM_RSA_FACTOR2).get());
    } else {
        std::array<std::uint8_t, 65> point{}; // 0x04 || x || y
        std::size_t size = 0;
        const BnPtr x = number(key, OSSL_PKEY_PARAM_EC_PUB_X);
        const BnPtr y = number(key, OSSL_PKEY_PARAM_EC_PUB_Y);

        point[0] = 0x04;
        size = BN_bn2binpad(x.get(), point.data() + 1, 32) == 32 && BN_bn2binpad(y.get(), point.data() + 33, 32) == 32 ? point.size() : 0;
        if (size == 0) failed("ECDSA public point");
        put(blob, "nistp256");
        put(blob, point);
        put(secret, "nistp256");
        put(secret, point);
        put_mpint(secret, number(key, OSSL_PKEY_PARAM_PRIV_KEY).get());
    }
}

PkeyPtr make_key(const std::string_view algorithm)
{
    EVP_PKEY* key = nullptr;

    if (algorithm == "ed25519") key = EVP_PKEY_Q_keygen(nullptr, nullptr, "ED25519");
    else if (algorithm == "rsa3072") key = EVP_PKEY_Q_keygen(nullptr, nullptr, "RSA", static_cast<std::size_t>(3072));
    else if (algorithm == "rsa4096") key = EVP_PKEY_Q_keygen(nullptr, nullptr, "RSA", static_cast<std::size_t>(4096));
    else if (algorithm == "ecdsa-p256") key = EVP_PKEY_Q_keygen(nullptr, nullptr, "EC", "P-256");
    else throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultInvalidGenerator, "unknown key algorithm");
    if (key == nullptr) failed("key generation");
    return PkeyPtr(key, EVP_PKEY_free);
}

// aes256-ctr under bcrypt_pbkdf(passphrase, salt): 32 bytes of key then 16 of counter
Buffer encrypt(const Buffer& plain, const Buffer& passphrase, const Bytes salt, const unsigned rounds)
{
    Buffer material;
    Buffer out;
    int size = 0;
    const std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);

    material.resize(48);
    out.resize(plain.size());
    if (bcrypt_pbkdf(reinterpret_cast<const char*>(passphrase.data()), passphrase.size(), salt.data(), salt.size(), material.data(), material.size(), rounds) != 0) failed("bcrypt_pbkdf");
    if (!context || EVP_EncryptInit_ex(context.get(), EVP_aes_256_ctr(), nullptr, material.data(), material.data() + 32) != 1
        || EVP_EncryptUpdate(context.get(), out.data(), &size, plain.data(), static_cast<int>(plain.size())) != 1)
        failed("aes256-ctr");
    return out;
}

// PEM like armor, 70 characters a line
Buffer armor(const Buffer& binary)
{
    std::string text = xnote::vault::generator::encode(binary.span(), "base64");
    Buffer out;
    const std::function<void(std::string_view)> append = [&out](const std::string_view part) {
        out.append(Bytes(reinterpret_cast<const std::uint8_t*>(part.data()), part.size()));
    };

    out.reserve(text.size() + text.size() / 70 + 80);
    append("-----BEGIN OPENSSH PRIVATE KEY-----\n");
    for (std::size_t from = 0; from < text.size(); from += 70) {
        append(std::string_view(text).substr(from, 70));
        append("\n");
    }
    append("-----END OPENSSH PRIVATE KEY-----\n");
    xnote::crypto::memory::wipe(text.data(), text.size());
    return out;
}

} // namespace

xnote::vault::ssh::Key xnote::vault::ssh::generate(const std::string_view algorithm, const xnote::crypto::SecureBuffer& passphrase, const std::string_view comment, const unsigned rounds)
{
    if (passphrase.size() < 8) throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultInvalidGenerator, "a passphrase of 8 characters at least");
    if (comment.size() > 200 || std::any_of(comment.begin(), comment.end(), [](const char c) {return static_cast<unsigned char>(c) < 0x20;}))
        throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultInvalidGenerator, "the comment is not valid");
    const PkeyPtr key = make_key(algorithm);
    xnote::vault::ssh::Key out;
    Buffer blob;
    Buffer fields;
    Buffer plain;
    Buffer file;
    Buffer options;
    std::array<std::uint8_t, 32> digest{};
    const std::vector<std::uint8_t> salt = xnote::crypto::random::bytes(XNOTE_SSH_SALT);
    const std::vector<std::uint8_t> check = xnote::crypto::random::bytes(4);

    out.type = algorithm == "ed25519" ? "ssh-ed25519" : algorithm == "ecdsa-p256" ? "ecdsa-sha2-nistp256" : "ssh-rsa";
    encode(key.get(), out.type, blob, fields);
    plain.append(check);
    plain.append(check); // twice: a wrong passphrase is seen at decryption
    plain.append(fields.span());
    put(plain, comment);
    for (std::uint8_t pad = 1; plain.size() % XNOTE_SSH_BLOCK != 0; ++pad)
        plain.append(Bytes(&pad, 1));
    constexpr std::string_view magic("openssh-key-v1", 15); // with its NUL

    file.append(Bytes(reinterpret_cast<const std::uint8_t*>(magic.data()), magic.size()));
    put(file, "aes256-ctr");
    put(file, "bcrypt");
    put(options, Bytes(salt));
    put_u32(options, rounds);
    put(file, options.span());
    put_u32(file, 1); // one key
    put(file, blob.span());
    put(file, encrypt(plain, passphrase, salt, rounds).span());
    if (EVP_Digest(blob.data(), blob.size(), digest.data(), nullptr, EVP_sha256(), nullptr) != 1) failed("SHA-256");
    out.fingerprint = "SHA256:" + xnote::vault::generator::encode(digest, "base64");
    out.fingerprint.erase(out.fingerprint.find_last_not_of('=') + 1);
    out.publicLine = out.type + " " + xnote::vault::generator::encode(blob.span(), "base64");
    if (!comment.empty()) out.publicLine += " " + std::string(comment);
    out.privateText = armor(file);
    return out;
}
