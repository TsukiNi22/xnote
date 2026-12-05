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
##  @file Kdf.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/Kdf.hpp"
#include <openssl/core_names.h>
#include <openssl/params.h>
#include <openssl/kdf.h>
#include <cstdint>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include <mutex>
#include <span>

/* ------------------------------- helpers ------------------------------- */

namespace {

constexpr std::size_t ARGON2_SALT_MIN = 8; // RFC 9106 3.1
constexpr std::size_t ARGON2_TAG_MIN = 4;

using Kdf = std::unique_ptr<EVP_KDF, decltype(&EVP_KDF_free)>;
using KdfContext = std::unique_ptr<EVP_KDF_CTX, decltype(&EVP_KDF_CTX_free)>;

std::mutex argon2_lock; // one Argon2id at a time (64 MiB each)

_noreturn void backend(const std::string& step)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoBackend, step);
}

// An octet string parameter (OpenSSL wants a pointer even for 0 bytes)
OSSL_PARAM octets(const char* name, const std::span<const std::uint8_t> bytes)
{
    static std::uint8_t empty = 0;

    return OSSL_PARAM_construct_octet_string(name, bytes.empty() ? &empty : const_cast<std::uint8_t*>(bytes.data()), bytes.size());
}

void derive(const char* algorithm, std::vector<OSSL_PARAM>& params, xnote::crypto::SecureBuffer& out)
{
    Kdf kdf(EVP_KDF_fetch(nullptr, algorithm, nullptr), &EVP_KDF_free);

    if (!kdf) _unlikely
        backend(std::string(algorithm) + " not available");
    KdfContext ctx(EVP_KDF_CTX_new(kdf.get()), &EVP_KDF_CTX_free);
    if (!ctx) _unlikely
        backend(std::string(algorithm) + " context");
    params.push_back(OSSL_PARAM_construct_end());
    if (EVP_KDF_derive(ctx.get(), out.data(), out.size(), params.data()) != 1) _unlikely
        backend(std::string(algorithm) + " derive");
}

}

/* -------------------------------- argon2 ------------------------------- */

void xnote::crypto::kdf::check(const xnote::crypto::Argon2Params& params)
{
    if (params.lanes < 1 || params.lanes > xnote::crypto::ARGON2_LANES_MAX) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidParameters, "lanes " + std::to_string(params.lanes));
    if (params.iterations < 1 || params.iterations > xnote::crypto::ARGON2_ITERATIONS_MAX) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidParameters, "iterations " + std::to_string(params.iterations));
    if (params.memory < 8 * params.lanes || params.memory > xnote::crypto::ARGON2_MEMORY_MAX) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidParameters, "memory " + std::to_string(params.memory) + " KiB");
}

xnote::crypto::SecureBuffer xnote::crypto::kdf::argon2id(const xnote::crypto::SecureBuffer& password, const std::span<const std::uint8_t> salt, const xnote::crypto::Argon2Params& params, const std::size_t length, const std::span<const std::uint8_t> secret, const std::span<const std::uint8_t> ad)
{
    xnote::crypto::SecureBuffer key;
    std::uint32_t iterations = params.iterations;
    std::uint32_t lanes = params.lanes;
    std::uint32_t memory = params.memory;
    std::uint32_t threads = 1; // more needs the thread pool of OpenSSL (OSSL_set_max_threads)
    std::vector<OSSL_PARAM> list;

    xnote::crypto::kdf::check(params);
    if (salt.size() < ARGON2_SALT_MIN) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidParameters, "salt of " + std::to_string(salt.size()) + " bytes");
    if (length < ARGON2_TAG_MIN || length > UINT32_MAX) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidSize, "key of " + std::to_string(length) + " bytes");
    key.resize(length);
    list.push_back(octets(OSSL_KDF_PARAM_PASSWORD, password.span()));
    list.push_back(octets(OSSL_KDF_PARAM_SALT, salt));
    list.push_back(OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ITER, &iterations));
    list.push_back(OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ARGON2_LANES, &lanes));
    list.push_back(OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ARGON2_MEMCOST, &memory));
    list.push_back(OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_THREADS, &threads));
    if (!secret.empty())
        list.push_back(octets(OSSL_KDF_PARAM_SECRET, secret));
    if (!ad.empty())
        list.push_back(octets(OSSL_KDF_PARAM_ARGON2_AD, ad));
    std::lock_guard<std::mutex> guard(argon2_lock);
    derive("ARGON2ID", list, key);
    return key;
}

/* --------------------------------- hkdf -------------------------------- */

xnote::crypto::SecureBuffer xnote::crypto::kdf::hkdf(const xnote::crypto::SecureBuffer& ikm, const std::span<const std::uint8_t> salt, const std::span<const std::uint8_t> info, const std::size_t length, const xnote::crypto::Digest digest)
{
    const std::size_t hash_size = digest == xnote::crypto::Digest::Sha512 ? 64 : 32;
    char name[16] = {};
    xnote::crypto::SecureBuffer key;
    std::vector<OSSL_PARAM> list;

    if (ikm.empty()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidKey, "empty input key");
    if (length < 1 || length > 255 * hash_size) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidSize, "key of " + std::to_string(length) + " bytes");
    key.resize(length);
    std::string(digest == xnote::crypto::Digest::Sha512 ? "SHA512" : "SHA256").copy(name, sizeof(name) - 1);
    list.push_back(OSSL_PARAM_construct_utf8_string(OSSL_KDF_PARAM_DIGEST, name, 0));
    list.push_back(octets(OSSL_KDF_PARAM_KEY, ikm.span()));
    if (!salt.empty())
        list.push_back(octets(OSSL_KDF_PARAM_SALT, salt));
    if (!info.empty())
        list.push_back(octets(OSSL_KDF_PARAM_INFO, info));
    derive("HKDF", list, key);
    return key;
}
