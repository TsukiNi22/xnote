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
##  @file BlobService.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobService.hpp"
#include <string_view>
#include <cstdint>
#include <cstddef>

xnote::storage::blobs::UploadResult xnote::storage::blobs::BlobService::upload(const std::string_view declared, const std::uint64_t length, const xnote::storage::blobs::BodyPump& pump)
{
    (void)declared;
    (void)length;
    (void)pump;
    return {};
}

xnote::storage::blobs::Blob xnote::storage::blobs::BlobService::info(const std::string_view id) const
{
    (void)id;
    return {};
}

void xnote::storage::blobs::BlobService::read(const xnote::storage::blobs::Blob& blob, const xnote::storage::blobs::ByteRange range, const xnote::crypto::ByteSink& sink) const
{
    (void)blob;
    (void)range;
    (void)sink;
}

void xnote::storage::blobs::BlobService::remove(const std::string_view id)
{
    (void)id;
}

std::size_t xnote::storage::blobs::BlobService::sweep(void)
{
    return 0;
}
