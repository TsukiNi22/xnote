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
##  @file Server.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#include "xnote/server/Server.hpp"
#include <httplib.h>
#include <string>

xnote::server::Server::Server(const xnote::server::ServerConfig& config)
: _config{config}
{
    /* Nothing */
}

xnote::server::Server::~Server() noexcept
{
    /* Nothing */
}

void xnote::server::Server::start(void)
{
    /* Nothing */
}

void xnote::server::Server::stop(void) noexcept
{
    /* Nothing */
}

std::string xnote::server::Server::getLaunchUrl(void) const
{
    /* Nothing */
    return {};
}
