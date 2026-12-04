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
##  @file Base.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#include "xnote/storage/Base.hpp"
#include <filesystem>
#include <string>

void xnote::storage::Base::create(const std::filesystem::path& folder, const xnote::storage::Mode mode, const std::string& name)
{
    /* Nothing */
}

bool xnote::storage::Base::isBase(const std::filesystem::path& folder)
{
    /* Nothing */
    return {};
}

void xnote::storage::Base::open(const bool read_only)
{
    /* Nothing */
}

void xnote::storage::Base::close(void) noexcept
{
    /* Nothing */
}

xnote::storage::Base::~Base() noexcept
{
    /* Nothing */
}
