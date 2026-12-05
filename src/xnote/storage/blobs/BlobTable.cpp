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
##  @file BlobTable.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobTable.hpp"
#include <string_view>
#include <optional>
#include <cstdint>
#include <string>
#include <set>

void xnote::storage::blobs::BlobTable::insert(const xnote::storage::blobs::Draft& draft, const std::int64_t created)
{
    (void)draft;
    (void)created;
}

std::optional<xnote::storage::blobs::Blob> xnote::storage::blobs::BlobTable::find(const std::string_view id) const
{
    (void)id;
    return {};
}

std::optional<xnote::storage::blobs::Blob> xnote::storage::blobs::BlobTable::findByHash(const std::string_view hash) const
{
    (void)hash;
    return {};
}

bool xnote::storage::blobs::BlobTable::remove(const std::string_view id)
{
    (void)id;
    return false;
}

std::set<std::string> xnote::storage::blobs::BlobTable::ids(void) const
{
    return {};
}

std::optional<xnote::storage::Ref> xnote::storage::blobs::BlobTable::liveUser(const std::string_view id) const
{
    (void)id;
    return {};
}

std::set<std::string> xnote::storage::blobs::BlobTable::unused(void) const
{
    return {};
}
