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
##  @file BlobStore.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobStore.hpp"
#include <string_view>
#include <filesystem>
#include <cstdint>
#include <cstddef>
#include <utility>
#include <memory>
#include <string>
#include <set>

std::shared_ptr<xnote::storage::blobs::BlobUpload> xnote::storage::blobs::BlobStore::begin(const std::string_view declared, const std::uint64_t length)
{
    (void)declared;
    (void)length;
    return {};
}

void xnote::storage::blobs::BlobStore::publish(const xnote::storage::blobs::Draft& draft)
{
    (void)draft;
}

void xnote::storage::blobs::BlobStore::discard(const xnote::storage::blobs::Draft& draft) noexcept
{
    (void)draft;
}

void xnote::storage::blobs::BlobStore::read(const xnote::storage::blobs::Blob& blob, const xnote::storage::blobs::ByteRange range, const xnote::crypto::ByteSink& sink)
{
    (void)blob;
    (void)range;
    (void)sink;
}

bool xnote::storage::blobs::BlobStore::erase(const std::string_view id) noexcept
{
    (void)id;
    return false;
}

std::size_t xnote::storage::blobs::BlobStore::sweep(const std::set<std::string>& known)
{
    (void)known;
    return 0;
}

void xnote::storage::blobs::BlobStore::close(void) noexcept
{
    /* Nothing */
}

xnote::storage::blobs::BlobStore::BlobStore(const std::filesystem::path& folder, const bool overwrite)
: _folder{folder}, _overwrite{overwrite}
{
    /* Nothing */
}

xnote::storage::blobs::BlobStore::BlobStore(const std::filesystem::path& folder, xnote::crypto::SecureBuffer root, xnote::crypto::SecureBuffer dedup)
: _folder{folder}, _sealed{true}, _overwrite{true}, _root{std::move(root)}, _dedup{std::move(dedup)}
{
    /* Nothing */
}

xnote::storage::blobs::BlobStore::~BlobStore() noexcept
{
    /* Nothing */
}
