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
##  @file Format.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/Format.hpp"

/* -------------------------------- header ------------------------------- */

std::size_t xnote::storage::sealed::format::headerSize(const std::span<const std::uint8_t, xnote::storage::sealed::HEADER_BODY_OFFSET> prefix)
{
    /* Nothing */
    return {};
}

xnote::storage::sealed::Header xnote::storage::sealed::format::parse(const std::span<const std::uint8_t> bytes, const std::uint64_t file_size)
{
    /* Nothing */
    return {};
}

std::vector<std::uint8_t> xnote::storage::sealed::format::serialize(const xnote::storage::sealed::Header& header)
{
    /* Nothing */
    return {};
}

std::array<std::uint8_t, xnote::storage::sealed::CHECK_SIZE> xnote::storage::sealed::format::headerCheck(const std::span<const std::uint8_t> header)
{
    /* Nothing */
    return {};
}

/* ------------------------------- counter ------------------------------- */

std::optional<xnote::storage::sealed::Counter> xnote::storage::sealed::format::readCounter(const std::span<const std::uint8_t> header, const std::span<const std::uint8_t> file_id)
{
    /* Nothing */
    return {};
}

std::array<std::uint8_t, xnote::storage::sealed::COUNTER_RECORD_SIZE> xnote::storage::sealed::format::counterRecord(const xnote::storage::sealed::Counter& counter, const std::span<const std::uint8_t> file_id)
{
    /* Nothing */
    return {};
}

std::size_t xnote::storage::sealed::format::counterOffset(const xnote::storage::sealed::Counter& next)
{
    /* Nothing */
    return {};
}

/* -------------------------- authenticated data ------------------------- */

std::vector<std::uint8_t> xnote::storage::sealed::format::binding(const xnote::storage::sealed::Header& header)
{
    /* Nothing */
    return {};
}

std::vector<std::uint8_t> xnote::storage::sealed::format::slotAad(const xnote::storage::sealed::Header& header, const std::size_t slot)
{
    /* Nothing */
    return {};
}

std::vector<std::uint8_t> xnote::storage::sealed::format::regionAad(const xnote::storage::sealed::Header& header, const std::size_t region)
{
    /* Nothing */
    return {};
}

/* --------------------------------- body -------------------------------- */

std::uint64_t xnote::storage::sealed::format::padme(const std::uint64_t size)
{
    /* Nothing */
    return {};
}

std::uint64_t xnote::storage::sealed::format::regionOffset(const xnote::storage::sealed::Header& header, const std::size_t region)
{
    /* Nothing */
    return {};
}

std::size_t xnote::storage::sealed::format::slotOffset(const xnote::storage::sealed::Header& header, const std::size_t slot)
{
    /* Nothing */
    return {};
}
