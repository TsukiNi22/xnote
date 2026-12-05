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
    #include <filesystem>      // std::filesystem::path
    #include <cstdint>         // std::uintmax_t

namespace xnote::guard { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// What the sealed format does not do: its self-destruct overwrites the key slots of base.xnote, base.prev and the temporary
// file in place (storage/sealed, task 2.B) and the duress `wipe` action runs inside its unlock. The opener calls shred() on
// what a destroyed base left in its folder (a file the format does not know), so the folder goes too. Every file is overwritten
// with random bytes and flushed before it is removed. Known limit: a flash medium (wear levelling) or a copy-on-write file
// system may keep the old blocks; the Argon2id cost is what protects an offline copy.
class Destruct {
    public:
        // ---------- Pre-Function -------- //
        _cold static std::uintmax_t shred(const std::filesystem::path& folder); // every file overwritten, flushed, removed, then the folder; the bytes overwritten; GuardDestroy when something stays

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
