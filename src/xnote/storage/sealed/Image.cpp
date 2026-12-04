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
##  @file Image.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/Image.hpp"

/* ------------------------------ connection ----------------------------- */

sqlite3* xnote::storage::sealed::image::create(void)
{
    /* Nothing */
    return {};
}

sqlite3* xnote::storage::sealed::image::open(xnote::crypto::SecureBuffer&& image, const bool read_only)
{
    /* Nothing */
    return {};
}

void xnote::storage::sealed::image::configure(sqlite3* db)
{
    /* Nothing */
}

/* -------------------------------- image -------------------------------- */

std::span<const std::uint8_t> xnote::storage::sealed::image::view(sqlite3* db)
{
    /* Nothing */
    return {};
}

std::int64_t xnote::storage::sealed::image::changes(sqlite3* db) noexcept
{
    /* Nothing */
    return {};
}
