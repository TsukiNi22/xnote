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
##  @file Sniff.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/storage/blobs/Sniff.hpp"
#include <string_view>
#include <optional>
#include <cstdint>
#include <string>
#include <span>

xnote::storage::blobs::Sniffed xnote::storage::blobs::Sniff::detect(const std::span<const std::uint8_t> head, const std::string_view declared)
{
    (void)head;
    (void)declared;
    return {};
}

std::string_view xnote::storage::blobs::Sniff::typeName(const xnote::storage::blobs::BlobType type)
{
    (void)type;
    return {};
}

std::optional<xnote::storage::blobs::BlobType> xnote::storage::blobs::Sniff::typeOf(const std::string_view mime)
{
    (void)mime;
    return {};
}

std::string_view xnote::storage::blobs::Sniff::extension(const std::string_view mime)
{
    (void)mime;
    return {};
}
