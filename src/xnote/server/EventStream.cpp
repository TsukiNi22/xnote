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
##  @file EventStream.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#include "xnote/server/EventStream.hpp"
#include <utility>
#include <chrono>
#include <string>
#include <mutex>

void xnote::server::EventStream::push(std::string frame)
{
    {
        std::lock_guard lock(this->_lock);

        if (this->_closed) return;
        if (this->_frames.size() >= this->_capacity) this->_frames.pop_front();
        this->_frames.push_back(std::move(frame));
    }
    this->_wake.notify_one();
}

bool xnote::server::EventStream::wait(const std::chrono::milliseconds timeout, std::string& out)
{
    std::unique_lock<std::mutex> lock(this->_lock);

    out.clear();
    this->_wake.wait_for(lock, timeout, [this]() {return this->_closed || !this->_frames.empty();});
    for (const std::string& frame: this->_frames)
        out += frame;
    this->_frames.clear();
    return !(this->_closed && out.empty());
}

void xnote::server::EventStream::close(void) noexcept
{
    {
        std::lock_guard lock(this->_lock);

        this->_closed = true;
    }
    this->_wake.notify_all();
}
