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
##  @file Destruct.hpp

File Description:
##  Self-destruct and duress: a base folder overwritten and removed
\**************************************************************/

#ifndef DESTRUCT_H
    #define DESTRUCT_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include "GuardType.hpp"   // xnote::guard::DuressAction
    #include <filesystem>      // std::filesystem::path
    #include <functional>      // std::function
    #include <cstdint>         // std::uintmax_t

namespace xnote::guard { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Called by the opener of the sealed bases (task 2.B, through the catalog of task 2.C): the failure counter and the slots
// are theirs, the destruction is this one. Every file is overwritten with random bytes and flushed before it is removed, so
// the header (salt, key slots) is gone first. Known limit: a flash medium (wear levelling) or a copy-on-write file system may
// keep the old blocks; the Argon2id cost is what protects an offline copy.
class Destruct {
    public:
        // ---------- Pre-Function -------- //
        _cold static std::uintmax_t shred(const std::filesystem::path& folder); // every file overwritten, flushed, removed, then the folder; the bytes overwritten; GuardDestroy when something stays
        _cold static void duress(const xnote::guard::DuressAction action, const std::filesystem::path& folder, const std::function<void(void)>& recreate); // Decoy: nothing; Wipe: shred, then recreate (a fresh empty base in the same folder)

        // ------------ Operator ---------- //
        Destruct& operator=(const Destruct& other) = delete;
        Destruct& operator=(Destruct&& other) = delete;

        // ---------- Constructor --------- //
        Destruct() = delete; // static helpers only

        Destruct(const Destruct& other) = delete;
        Destruct(Destruct&& other) = delete;

        // ----------- Destructor --------- //
        ~Destruct() = default;
};

} // namespace end
#endif /* DESTRUCT_H */
