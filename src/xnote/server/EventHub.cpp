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
##  @file EventHub.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#include "xnote/server/EventStream.hpp"
#include "xnote/server/EventHub.hpp"
#include <string_view>
#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include <mutex>

std::shared_ptr<xnote::server::EventStream> xnote::server::EventHub::subscribe(void)
{
    std::lock_guard lock(this->_lock);

    if (this->_closed || this->_streams.size() >= this->_max) return nullptr;
    this->_streams.push_back(std::make_shared<xnote::server::EventStream>());
    return this->_streams.back();
}

void xnote::server::EventHub::unsubscribe(const std::shared_ptr<xnote::server::EventStream>& stream)
{
    std::lock_guard lock(this->_lock);

    std::erase(this->_streams, stream);
}

void xnote::server::EventHub::publish(const std::string_view type, const std::string_view json)
{
    std::string frame = "event: " + std::string(type) + "\ndata: ";
    std::vector<std::shared_ptr<xnote::server::EventStream>> streams;

    for (const char c: json) // a frame has one data line: the JSON writers never emit a raw newline, this is the guard
        frame += (c == '\n' || c == '\r') ? ' ' : c;
    frame += "\n\n";
    {
        std::lock_guard lock(this->_lock);

        streams = this->_streams;
    }
    for (const std::shared_ptr<xnote::server::EventStream>& stream: streams)
        stream->push(frame);
}

void xnote::server::EventHub::close(void) noexcept
{
    std::vector<std::shared_ptr<xnote::server::EventStream>> streams;

    {
        std::lock_guard lock(this->_lock);

        this->_closed = true;
        streams = this->_streams;
    }
    for (const std::shared_ptr<xnote::server::EventStream>& stream: streams)
        stream->close();
}

void xnote::server::EventHub::open(void)
{
    std::lock_guard lock(this->_lock);

    this->_closed = false;
}

std::size_t xnote::server::EventHub::count(void) const
{
    std::lock_guard lock(this->_lock);

    return this->_streams.size();
}
