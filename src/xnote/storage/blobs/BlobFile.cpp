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
##  @file BlobFile.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobFile.hpp"
#include <string_view>
#include <filesystem>
#include <cstdint>
#include <string>

bool xnote::storage::blobs::BlobFile::isId(const std::string_view id)
{
    (void)id;
    return false;
}

std::string xnote::storage::blobs::BlobFile::newId(void)
{
    return {};
}

std::filesystem::path xnote::storage::blobs::BlobFile::path(const std::filesystem::path& folder, const std::string_view id)
{
    (void)folder;
    (void)id;
    return {};
}

std::uint64_t xnote::storage::blobs::BlobFile::fileSize(const std::uint64_t plain_size, const bool sealed)
{
    (void)plain_size;
    (void)sealed;
    return 0;
}

std::uint64_t xnote::storage::blobs::BlobFile::recordCount(const std::uint64_t plain_size)
{
    (void)plain_size;
    return 0;
}

void xnote::storage::blobs::BlobFile::read(const std::filesystem::path& file, const std::string_view id, const std::uint64_t plain_size, const xnote::crypto::SecureBuffer* key, const xnote::storage::blobs::ByteRange range, const xnote::crypto::ByteSink& sink)
{
    (void)file;
    (void)id;
    (void)plain_size;
    (void)key;
    (void)range;
    (void)sink;
}

bool xnote::storage::blobs::BlobFile::erase(const std::filesystem::path& file, const bool overwrite) noexcept
{
    (void)file;
    (void)overwrite;
    return false;
}
