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
##  @file Digest.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/Digest.hpp"
#include <openssl/core_names.h>
#include <openssl/params.h>
#include <openssl/evp.h>
#include <cstdint>
#include <memory>
#include <string>
#include <span>

struct xnote::storage::blobs::Digest::Impl {
    EVP_MD_CTX* hash = nullptr; // SHA-256
    EVP_MAC* mac = nullptr; // HMAC-SHA-256
    EVP_MAC_CTX* macCtx = nullptr;
    bool done = false;
};

namespace {

[[noreturn]] void fail(const char* what)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoBackend, what);
}

}

void xnote::storage::blobs::Digest::update(const std::span<const std::uint8_t> bytes)
{
    if (this->_impl->done) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidState, "digest finished");
    if (this->_impl->macCtx) {
        if (EVP_MAC_update(this->_impl->macCtx, bytes.data(), bytes.size()) != 1) _unlikely fail("HMAC update");
    } else if (EVP_DigestUpdate(this->_impl->hash, bytes.data(), bytes.size()) != 1) _unlikely fail("SHA-256 update");
}

std::string xnote::storage::blobs::Digest::finish(void)
{
    std::string out(xnote::storage::blobs::HASH_SIZE, '\0');
    std::size_t size = out.size();
    unsigned int length = 0;

    if (this->_impl->done) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidState, "digest finished");
    this->_impl->done = true;
    if (this->_impl->macCtx) {
        if (EVP_MAC_final(this->_impl->macCtx, reinterpret_cast<unsigned char*>(out.data()), &size, out.size()) != 1) _unlikely fail("HMAC final");
    } else if (EVP_DigestFinal_ex(this->_impl->hash, reinterpret_cast<unsigned char*>(out.data()), &length) != 1) _unlikely fail("SHA-256 final");
    return out;
}

xnote::storage::blobs::Digest::Digest(void)
: _impl{std::make_unique<xnote::storage::blobs::Digest::Impl>()}
{
    this->_impl->hash = EVP_MD_CTX_new();
    if (!this->_impl->hash || EVP_DigestInit_ex(this->_impl->hash, EVP_sha256(), nullptr) != 1) _unlikely fail("SHA-256 init");
}

xnote::storage::blobs::Digest::Digest(const xnote::crypto::SecureBuffer& key)
: _impl{std::make_unique<xnote::storage::blobs::Digest::Impl>()}
{
    char name[] = "SHA256";
    OSSL_PARAM params[2] = {OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_DIGEST, name, 0), OSSL_PARAM_construct_end()};

    this->_impl->mac = EVP_MAC_fetch(nullptr, "HMAC", nullptr);
    if (!this->_impl->mac) _unlikely fail("HMAC fetch");
    this->_impl->macCtx = EVP_MAC_CTX_new(this->_impl->mac);
    if (!this->_impl->macCtx || EVP_MAC_init(this->_impl->macCtx, key.data(), key.size(), params) != 1) _unlikely fail("HMAC init");
}

xnote::storage::blobs::Digest::~Digest() noexcept
{
    if (!this->_impl) return;
    if (this->_impl->macCtx) EVP_MAC_CTX_free(this->_impl->macCtx);
    if (this->_impl->mac) EVP_MAC_free(this->_impl->mac);
    if (this->_impl->hash) EVP_MD_CTX_free(this->_impl->hash);
}
