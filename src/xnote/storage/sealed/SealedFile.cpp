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
##  @file SealedFile.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/SealedFile.hpp"

/* ------------------------------ lifecycle ------------------------------ */

xnote::storage::sealed::SealedFile::~SealedFile() noexcept
{
    /* Nothing */
}

xnote::storage::sealed::Header xnote::storage::sealed::SealedFile::probe(const std::filesystem::path& folder)
{
    /* Nothing */
    return {};
}

void xnote::storage::sealed::SealedFile::create(const xnote::storage::sealed::CreateSpec& spec, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress, const std::span<const std::uint8_t> image, const std::span<const std::uint8_t> other)
{
    /* Nothing */
}

void xnote::storage::sealed::SealedFile::close(void) noexcept
{
    /* Nothing */
}

/* -------------------------------- unlock ------------------------------- */

xnote::storage::sealed::UnlockResult xnote::storage::sealed::SealedFile::unlock(const xnote::crypto::SecureBuffer& passphrase, xnote::crypto::SecureBuffer& image)
{
    /* Nothing */
    return {};
}

void xnote::storage::sealed::SealedFile::readHeader_(void)
{
    /* Nothing */
}

void xnote::storage::sealed::SealedFile::writeCounter_(const xnote::storage::sealed::Counter& counter)
{
    /* Nothing */
}

xnote::crypto::SecureBuffer xnote::storage::sealed::SealedFile::readRegion_(void)
{
    /* Nothing */
    return {};
}

/* --------------------------------- save -------------------------------- */

void xnote::storage::sealed::SealedFile::save(const std::span<const std::uint8_t> image)
{
    /* Nothing */
}

void xnote::storage::sealed::SealedFile::rewriteClear(const xnote::storage::sealed::Header& clear)
{
    /* Nothing */
}

void xnote::storage::sealed::SealedFile::write_(const std::span<const std::uint8_t> image, const std::span<const std::uint8_t> other)
{
    /* Nothing */
}

/* ------------------------------- destroy ------------------------------- */

void xnote::storage::sealed::SealedFile::overwriteSlots_(const std::filesystem::path& file, const bool both) noexcept
{
    /* Nothing */
}

void xnote::storage::sealed::SealedFile::destroy_(void) noexcept
{
    /* Nothing */
}
