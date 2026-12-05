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
#include <utils/utils.hpp>
#include "xnote/storage/blobs/Digest.hpp"
#include <cstdint>
#include <memory>
#include <string>
#include <span>

struct xnote::storage::blobs::Digest::Impl {
    int unused = 0; // the EVP contexts come with the bodies
};

void xnote::storage::blobs::Digest::update(const std::span<const std::uint8_t> bytes)
{
    (void)bytes;
}

std::string xnote::storage::blobs::Digest::finish(void)
{
    return {};
}

xnote::storage::blobs::Digest::Digest(void)
{
    /* Nothing */
}

xnote::storage::blobs::Digest::Digest(const xnote::crypto::SecureBuffer& key)
{
    (void)key;
}

xnote::storage::blobs::Digest::~Digest() noexcept
{
    /* Nothing */
}
