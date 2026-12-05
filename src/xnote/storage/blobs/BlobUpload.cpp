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
##  @file BlobUpload.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobUpload.hpp"
#include <string_view>
#include <filesystem>
#include <cstdint>
#include <span>

void xnote::storage::blobs::BlobUpload::start_(void)
{
    /* Nothing */
}

void xnote::storage::blobs::BlobUpload::write(const std::span<const std::uint8_t> bytes)
{
    (void)bytes;
}

xnote::storage::blobs::Draft xnote::storage::blobs::BlobUpload::finish(void)
{
    return {};
}

void xnote::storage::blobs::BlobUpload::abort(void) noexcept
{
    /* Nothing */
}

xnote::storage::blobs::BlobUpload::BlobUpload(const std::filesystem::path& folder, const std::string_view id, const std::string_view declared, const std::uint64_t expected, const xnote::crypto::SecureBuffer* key, const xnote::crypto::SecureBuffer* dedup_key)
{
    (void)folder;
    (void)id;
    (void)declared;
    (void)expected;
    (void)key;
    (void)dedup_key;
}

xnote::storage::blobs::BlobUpload::~BlobUpload() noexcept
{
    /* Nothing */
}
