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
##  @file Discovery.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/IBaseOpener.hpp"
#include "xnote/install/InstallType.hpp"
#include "xnote/install/Discovery.hpp"
#include <string_view>
#include <filesystem>
#include <optional>
#include <mutex>
#include <algorithm>
#include <exception>
#include <utility>
#include <cstddef>
#include <string>
#include <vector>
#include <set>

#define XNOTE_ID_MAX 64 // characters of a base id

namespace fs = std::filesystem;

/* ------------------------------- Discovery ------------------------------- */

xnote::install::Discovery::Discovery(const xnote::install::IBaseOpener& opener, std::vector<std::filesystem::path> roots, const std::size_t maxPerRoot)
: _opener{opener}, _roots{std::move(roots)}, _maxPerRoot{maxPerRoot}
{
}

void xnote::install::Discovery::addFolder(const std::filesystem::path& folder)
{
    std::lock_guard<std::mutex> lock(this->_lock);

    this->_folders.push_back(folder);
}

void xnote::install::Discovery::exclude(const std::filesystem::path& folder)
{
    std::error_code error;
    const fs::path real = fs::weakly_canonical(folder, error);
    std::lock_guard<std::mutex> lock(this->_lock);

    this->_excluded.push_back(error ? folder : real);
}

std::vector<xnote::install::BaseEntry> xnote::install::Discovery::scan(void) const
{
    std::vector<xnote::install::BaseEntry> found;
    std::set<fs::path> seen; // the same real folder reached through two roots
    std::vector<fs::path> added;

    {
        std::lock_guard<std::mutex> lock(this->_lock);

        seen.insert(this->_excluded.begin(), this->_excluded.end()); // already seen: never listed
        added = this->_folders;
    }

    for (const fs::path& root: this->_roots) {
        std::vector<fs::path> folders;
        std::error_code error;

        for (fs::directory_iterator it(root, error), end; !error && it != end; it.increment(error)) {
            std::error_code status;

            if (it->is_symlink(status) || !it->is_directory(status) || status) continue;
            folders.push_back(it->path());
            if (folders.size() >= this->_maxPerRoot) break;
        }
        std::sort(folders.begin(), folders.end());
        for (const fs::path& folder: folders) {
            const fs::path real = fs::weakly_canonical(folder, error);

            if (!seen.insert(error ? folder : real).second) continue;
            try {
                std::optional<xnote::install::BaseEntry> entry = this->_opener.probe(folder);

                if (!entry) continue;
                entry->folder = folder;
                found.push_back(std::move(*entry));
            } catch (const std::exception&) { // a damaged or foreign folder is not offered
                continue;
            } catch (const utils::exception::IException&) {
                continue;
            }
        }
    }
    for (const fs::path& folder: added) { // the bases added by hand, once each
        std::error_code error;
        const fs::path real = fs::weakly_canonical(folder, error);

        if (!seen.insert(error ? folder : real).second) continue;
        try {
            std::optional<xnote::install::BaseEntry> entry = this->_opener.probe(folder);

            if (!entry) continue;
            entry->folder = folder;
            found.push_back(std::move(*entry));
        } catch (const std::exception&) {
            continue;
        } catch (const utils::exception::IException&) {
            continue;
        }
    }
    return found;
}

std::string xnote::install::Discovery::slug(const std::string_view name)
{
    std::string out;

    for (const char c: name) {
        const char lower = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;

        if ((lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9')) out += lower;
        else if (!out.empty() && out.back() != '-') out += '-';
    }
    while (!out.empty() && out.back() == '-')
        out.pop_back();
    if (out.size() > XNOTE_ID_MAX) out.resize(XNOTE_ID_MAX);
    while (!out.empty() && out.back() == '-')
        out.pop_back();
    return out.empty() ? "base" : out;
}
