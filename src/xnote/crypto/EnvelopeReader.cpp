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
##  @file EnvelopeReader.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/EnvelopeReader.hpp"
#include <cstdint>
#include <span>

xnote::crypto::EnvelopeReader::EnvelopeReader(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> aad, xnote::crypto::ByteSink sink)
{
    /* Nothing */
}

xnote::crypto::EnvelopeReader::~EnvelopeReader() noexcept
{
    /* Nothing */
}

void xnote::crypto::EnvelopeReader::open_(const bool last)
{
    /* Nothing */
}

void xnote::crypto::EnvelopeReader::read(const std::span<const std::uint8_t> sealed)
{
    /* Nothing */
}

void xnote::crypto::EnvelopeReader::finish(void)
{
    /* Nothing */
}
