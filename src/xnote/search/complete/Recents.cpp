/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 07/12/2026 by @author Tsukini

File Name:
##  @file Recents.cpp

File Description:
##  Recent items of the palette, per base, in the RAM of the server only
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/search/complete/Recents.hpp"
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include <mutex>

/* ------------------------------- check ------------------------------- */

std::vector<std::string> xnote::search::complete::Recents::check(const std::vector<std::string>& items)
{
    std::vector<std::string> out;

    if (items.size() > XNOTE_RECENTS_MAX) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "items: 8 at most");
    for (const std::string& item: items) {
        if (item.empty() || item.size() > XNOTE_RECENTS_KEY_MAX) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "items: 1 to 160 bytes each");
        for (const char c: item)
            if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "items: control character");
        if (std::find(out.begin(), out.end(), item) == out.end()) out.push_back(item);
    }
    return out;
}

/* ------------------------------- list ------------------------------- */

std::vector<std::string> xnote::search::complete::Recents::get(const std::string& base, const std::uintptr_t open) const
{
    std::lock_guard<std::mutex> lock(this->_lock);
    const auto found = this->_bases.find(base);

    if (found == this->_bases.end() || found->second.open != open) return {};
    return found->second.items;
}

void xnote::search::complete::Recents::put(const std::string& base, const std::uintptr_t open, const std::vector<std::string>& items)
{
    std::lock_guard<std::mutex> lock(this->_lock);

    this->_bases[base] = {open, items};
}

void xnote::search::complete::Recents::forget(const std::string& base)
{
    std::lock_guard<std::mutex> lock(this->_lock);

    this->_bases.erase(base);
}

void xnote::search::complete::Recents::clear(void)
{
    std::lock_guard<std::mutex> lock(this->_lock);

    this->_bases.clear();
}

xnote::search::complete::Recents::~Recents()
{
    this->clear();
}
