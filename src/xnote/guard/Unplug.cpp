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
##  @file Unplug.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/guard/Unplug.hpp"
#include <filesystem>
#include <optional>
#include <cstdint>
#include <string>

void xnote::guard::Unplug::add(const std::string& id, const std::filesystem::path& folder, const xnote::guard::DeviceProbe& probe)
{
    this->_folders[id] = folder;
    this->_devices[id] = probe ? probe(folder) : std::nullopt;
}

void xnote::guard::Unplug::remove(const std::string& id)
{
    this->_folders.erase(id);
    this->_devices.erase(id);
}

std::optional<std::string> xnote::guard::Unplug::check(const xnote::guard::DeviceProbe& probe) const
{
    if (!probe) return std::nullopt;
    for (const auto &[id, folder]: this->_folders) {
        const std::optional<std::uint64_t> now = probe(folder);
        const std::optional<std::uint64_t>& before = this->_devices.at(id);

        if (!before.has_value()) continue; // never seen (no probe on this system, a folder created later): nothing to compare
        if (!now.has_value() || *now != *before) return id;
    }
    return std::nullopt;
}
