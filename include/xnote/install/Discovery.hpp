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
##  @file Discovery.hpp

File Description:
##  Base discovery: the sub-folders of the roots (next to the binary, install folder) that hold a base, and the id of a folder
\**************************************************************/

#ifndef DISCOVERY_H
    #define DISCOVERY_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>   // _cold, _nodiscard
    #include "IBaseOpener.hpp"   // xnote::install::IBaseOpener
    #include "InstallType.hpp"   // BaseEntry
    #include <string_view>       // std::string_view
    #include <filesystem>        // std::filesystem::path
    #include <cstddef>           // std::size_t
    #include <string>            // std::string
    #include <vector>            // std::vector
    #include <mutex>             // std::mutex

namespace xnote::install { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// One level only: root/<folder>/ holds a base. A folder added by hand (the base of the command line) is probed too, wherever
// it is; a folder excluded is never listed (a base the app already holds open under its own id). Symbolic links are not followed; a folder that is not a base or that
// cannot be probed is skipped. The result is sorted by folder, ids are left empty
class Discovery {
    private:
        const xnote::install::IBaseOpener& _opener;
        std::vector<std::filesystem::path> _roots;
        std::size_t _maxPerRoot;
        mutable std::mutex _lock; // the two lists below
        std::vector<std::filesystem::path> _folders; // bases added by hand, as given
        std::vector<std::filesystem::path> _excluded; // canonical paths never listed

    public:
        // ---------- Pre-Function -------- //
        _cold void addFolder(const std::filesystem::path& folder); // a base folder outside the roots: probed at each scan
        _cold void exclude(const std::filesystem::path& folder); // never listed (its real path is what counts)
        _cold _nodiscard std::vector<xnote::install::BaseEntry> scan(void) const; // the folders found in every root, the same real folder once
        _cold _nodiscard static std::string slug(const std::string_view name); // [a-z0-9-]{1,64}: lower case, other characters become "-", never empty ("base")

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline const std::vector<std::filesystem::path>& roots(void) const {return this->_roots;};

        // ------------ Operator ---------- //
        Discovery& operator=(const Discovery& other) = delete;
        Discovery& operator=(Discovery&& other) = delete;

        // ---------- Constructor --------- //
        Discovery(const xnote::install::IBaseOpener& opener, std::vector<std::filesystem::path> roots, const std::size_t maxPerRoot = 256);

        Discovery(const Discovery& other) = delete;
        Discovery(Discovery&& other) = delete;

        // ----------- Destructor --------- //
        ~Discovery() = default;
};

} // namespace end
#endif /* DISCOVERY_H */
