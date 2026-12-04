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
##  @file Envelope.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/Envelope.hpp"
#include <cstdint>
#include <vector>
#include <span>

std::uint64_t xnote::crypto::envelope::sealedSize(const std::uint64_t plain_size)
{
    /* Nothing */
    return {};
}

std::uint64_t xnote::crypto::envelope::plainSize(const std::uint64_t sealed_size)
{
    /* Nothing */
    return {};
}

std::vector<std::uint8_t> xnote::crypto::envelope::seal(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> plain, const std::span<const std::uint8_t> aad)
{
    /* Nothing */
    return {};
}

xnote::crypto::SecureBuffer xnote::crypto::envelope::open(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> sealed, const std::span<const std::uint8_t> aad)
{
    /* Nothing */
    return {};
}
