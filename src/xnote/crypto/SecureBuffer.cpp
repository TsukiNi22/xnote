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
##  @file SecureBuffer.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/SecureBuffer.hpp"
#include <cstdint>
#include <cstddef>
#include <span>

/* ----------------------------- constructors ---------------------------- */

xnote::crypto::SecureBuffer::SecureBuffer(const std::size_t size)
{
    /* Nothing */
}

xnote::crypto::SecureBuffer::SecureBuffer(SecureBuffer&& other) noexcept
{
    /* Nothing */
}

xnote::crypto::SecureBuffer::~SecureBuffer() noexcept
{
    /* Nothing */
}

xnote::crypto::SecureBuffer& xnote::crypto::SecureBuffer::operator=(SecureBuffer&& other) noexcept
{
    /* Nothing */
    return *this;
}

/* ------------------------------- memory -------------------------------- */

void xnote::crypto::SecureBuffer::allocate_(const std::size_t capacity)
{
    /* Nothing */
}

void xnote::crypto::SecureBuffer::release_(void) noexcept
{
    /* Nothing */
}

void xnote::crypto::SecureBuffer::resize(const std::size_t size)
{
    /* Nothing */
}

void xnote::crypto::SecureBuffer::reserve(const std::size_t capacity)
{
    /* Nothing */
}

void xnote::crypto::SecureBuffer::append(const std::span<const std::uint8_t> bytes)
{
    /* Nothing */
}

void xnote::crypto::SecureBuffer::wipe(void) noexcept
{
    /* Nothing */
}

void xnote::crypto::SecureBuffer::clear(void) noexcept
{
    /* Nothing */
}

/* -------------------------------- copy --------------------------------- */

xnote::crypto::SecureBuffer xnote::crypto::SecureBuffer::clone(void) const
{
    /* Nothing */
    return {};
}

bool xnote::crypto::SecureBuffer::equals(const xnote::crypto::SecureBuffer& other) const noexcept
{
    /* Nothing */
    return {};
}

xnote::crypto::SecureBuffer xnote::crypto::SecureBuffer::from(const std::span<const std::uint8_t> bytes)
{
    /* Nothing */
    return {};
}
