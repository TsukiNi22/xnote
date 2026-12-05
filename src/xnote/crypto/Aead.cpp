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
##  @file Aead.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/Random.hpp"
#include "xnote/crypto/Aead.hpp"
#include <openssl/evp.h>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <memory>
#include <vector>
#include <string>
#include <span>

/* ------------------------------- helpers ------------------------------- */

namespace {

constexpr std::size_t STEP = 1 << 30; // bytes per EVP call (int lengths)

using Context = std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>; // freed and cleansed

_noreturn void backend(const char* step)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoBackend, std::string("AES-256-GCM: ") + step);
}

void check_key(const xnote::crypto::SecureBuffer& key)
{
    if (key.size() != xnote::crypto::KEY_SIZE) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidKey, "key of " + std::to_string(key.size()) + " bytes");
}

Context start(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t, xnote::crypto::NONCE_SIZE> nonce, const bool encrypt)
{
    Context ctx(EVP_CIPHER_CTX_new(), &EVP_CIPHER_CTX_free);

    if (!ctx) _unlikely
        backend("context");
    // The default IV length of GCM is 96 bits
    if (EVP_CipherInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, key.data(), nonce.data(), encrypt ? 1 : 0) != 1) _unlikely
        backend("init");
    return ctx;
}

void update(EVP_CIPHER_CTX* ctx, const std::uint8_t* in, std::uint8_t* out, const std::size_t size)
{
    std::size_t done = 0;
    int written = 0;

    while (done < size) {
        const std::size_t step = std::min(size - done, STEP);

        if (EVP_CipherUpdate(ctx, out ? out + done : nullptr, &written, in + done, static_cast<int>(step)) != 1) _unlikely
            backend("update");
        done += step;
    }
}

}

/* --------------------------------- raw --------------------------------- */

void xnote::crypto::aead::encrypt(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t, xnote::crypto::NONCE_SIZE> nonce, const std::span<const std::uint8_t> aad, const std::span<const std::uint8_t> plain, const std::span<std::uint8_t> cipher, const std::span<std::uint8_t, xnote::crypto::TAG_SIZE> tag)
{
    int written = 0;

    check_key(key);
    if (cipher.size() != plain.size()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidSize, "cipher and plain sizes differ");
    Context ctx = start(key, nonce, true);
    update(ctx.get(), aad.data(), nullptr, aad.size());
    update(ctx.get(), plain.data(), cipher.data(), plain.size());
    if (EVP_EncryptFinal_ex(ctx.get(), cipher.data() + cipher.size(), &written) != 1) _unlikely
        backend("final");
    if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_GET_TAG, static_cast<int>(tag.size()), tag.data()) != 1) _unlikely
        backend("tag");
}

void xnote::crypto::aead::decrypt(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t, xnote::crypto::NONCE_SIZE> nonce, const std::span<const std::uint8_t> aad, const std::span<const std::uint8_t> cipher, const std::span<const std::uint8_t, xnote::crypto::TAG_SIZE> tag, const std::span<std::uint8_t> plain)
{
    std::uint8_t expected[xnote::crypto::TAG_SIZE];
    int written = 0;

    check_key(key);
    if (cipher.size() != plain.size()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidSize, "cipher and plain sizes differ");
    std::copy(tag.begin(), tag.end(), expected);
    Context ctx = start(key, nonce, false);
    update(ctx.get(), aad.data(), nullptr, aad.size());
    update(ctx.get(), cipher.data(), plain.data(), cipher.size());
    if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_TAG, static_cast<int>(sizeof(expected)), expected) != 1) _unlikely
        backend("tag");
    if (EVP_DecryptFinal_ex(ctx.get(), plain.data() + plain.size(), &written) != 1) {
        // Nothing of a refused text stays readable
        if (!plain.empty())
            OPENSSL_cleanse(plain.data(), plain.size());
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoAuthFailed);
    }
}

/* -------------------------------- sealed ------------------------------- */

std::vector<std::uint8_t> xnote::crypto::aead::seal(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> plain, const std::span<const std::uint8_t> aad)
{
    std::vector<std::uint8_t> sealed(xnote::crypto::NONCE_SIZE + plain.size() + xnote::crypto::TAG_SIZE);
    const std::span<std::uint8_t> out(sealed);

    check_key(key);
    xnote::crypto::random::fill(out.first<xnote::crypto::NONCE_SIZE>());
    xnote::crypto::aead::encrypt(key, out.first<xnote::crypto::NONCE_SIZE>(), aad, plain, out.subspan(xnote::crypto::NONCE_SIZE, plain.size()), out.last<xnote::crypto::TAG_SIZE>());
    return sealed;
}

xnote::crypto::SecureBuffer xnote::crypto::aead::open(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> sealed, const std::span<const std::uint8_t> aad)
{
    xnote::crypto::SecureBuffer plain;

    check_key(key);
    if (sealed.size() < xnote::crypto::NONCE_SIZE + xnote::crypto::TAG_SIZE) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoTruncated, std::to_string(sealed.size()) + " bytes");
    plain.resize(sealed.size() - xnote::crypto::NONCE_SIZE - xnote::crypto::TAG_SIZE);
    xnote::crypto::aead::decrypt(key, sealed.first<xnote::crypto::NONCE_SIZE>(), aad, sealed.subspan(xnote::crypto::NONCE_SIZE, plain.size()), sealed.last<xnote::crypto::TAG_SIZE>(), plain.span());
    return plain;
}
