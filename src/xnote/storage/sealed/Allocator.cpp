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
##  @file Allocator.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/Allocator.hpp"

/* ------------------------------- install ------------------------------- */

void xnote::storage::sealed::allocator::install(void)
{
    /* Nothing */
}

bool xnote::storage::sealed::allocator::isInstalled(void) noexcept
{
    /* Nothing */
    return {};
}

/* ------------------------------- adapters ------------------------------ */

void* xnote::storage::sealed::allocator::allocate(int size) noexcept
{
    /* Nothing */
    return {};
}

void xnote::storage::sealed::allocator::release(void* block) noexcept
{
    /* Nothing */
}

void* xnote::storage::sealed::allocator::reallocate(void* block, int size) noexcept
{
    /* Nothing */
    return {};
}

int xnote::storage::sealed::allocator::sizeOf(void* block) noexcept
{
    /* Nothing */
    return {};
}

int xnote::storage::sealed::allocator::roundup(int size) noexcept
{
    /* Nothing */
    return {};
}

int xnote::storage::sealed::allocator::init(void* data) noexcept
{
    /* Nothing */
    return {};
}

void xnote::storage::sealed::allocator::shutdown(void* data) noexcept
{
    /* Nothing */
}
