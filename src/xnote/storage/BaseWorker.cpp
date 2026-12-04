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
##  @file BaseWorker.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#include "xnote/storage/BaseWorker.hpp"
#include <functional>
#include <filesystem>
#include <thread>

xnote::storage::BaseWorker::BaseWorker(const std::filesystem::path& folder, const bool read_only)
: _base{folder}
{
    /* Nothing */
}

xnote::storage::BaseWorker::~BaseWorker() noexcept
{
    /* Nothing */
}

void xnote::storage::BaseWorker::loop_(std::stop_token stoken)
{
    /* Nothing */
}

void xnote::storage::BaseWorker::push_(std::function<void(void)> job)
{
    /* Nothing */
}

void xnote::storage::BaseWorker::stop(void) noexcept
{
    /* Nothing */
}

void xnote::storage::BaseWorker::setListener(std::function<void(const xnote::storage::Change&)> listener)
{
    /* Nothing */
}
