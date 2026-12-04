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
#include "xnote/crypto/Aead.hpp"
#include <cstdint>
#include <vector>
#include <span>

void xnote::crypto::aead::encrypt(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t, xnote::crypto::NONCE_SIZE> nonce, const std::span<const std::uint8_t> aad, const std::span<const std::uint8_t> plain, const std::span<std::uint8_t> cipher, const std::span<std::uint8_t, xnote::crypto::TAG_SIZE> tag)
{
    /* Nothing */
}

void xnote::crypto::aead::decrypt(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t, xnote::crypto::NONCE_SIZE> nonce, const std::span<const std::uint8_t> aad, const std::span<const std::uint8_t> cipher, const std::span<const std::uint8_t, xnote::crypto::TAG_SIZE> tag, const std::span<std::uint8_t> plain)
{
    /* Nothing */
}

std::vector<std::uint8_t> xnote::crypto::aead::seal(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> plain, const std::span<const std::uint8_t> aad)
{
    /* Nothing */
    return {};
}

xnote::crypto::SecureBuffer xnote::crypto::aead::open(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> sealed, const std::span<const std::uint8_t> aad)
{
    /* Nothing */
    return {};
}
