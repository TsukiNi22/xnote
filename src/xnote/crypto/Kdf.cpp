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
#include <cstdint>
#include <cstddef>
#include <span>

void xnote::crypto::kdf::check(const xnote::crypto::Argon2Params& params)
{
    /* Nothing */
}

xnote::crypto::SecureBuffer xnote::crypto::kdf::argon2id(const xnote::crypto::SecureBuffer& password, const std::span<const std::uint8_t> salt, const xnote::crypto::Argon2Params& params, const std::size_t length, const std::span<const std::uint8_t> secret, const std::span<const std::uint8_t> ad)
{
    /* Nothing */
    return {};
}

xnote::crypto::SecureBuffer xnote::crypto::kdf::hkdf(const xnote::crypto::SecureBuffer& ikm, const std::span<const std::uint8_t> salt, const std::span<const std::uint8_t> info, const std::size_t length, const xnote::crypto::Digest digest)
{
    /* Nothing */
    return {};
}
