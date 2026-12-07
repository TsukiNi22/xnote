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
##  @file Recents.hpp

File Description:
##  Recent items of the palette, per base, in the RAM of the server only
\**************************************************************/

#ifndef RECENTS_H
    #define RECENTS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>  // _cold, _hot, _nodiscard
    #include "CompleteType.hpp" // XNOTE_RECENTS_MAX
    #include <cstdint>          // std::uintptr_t
    #include <string>           // std::string
    #include <vector>           // std::vector
    #include <mutex>            // std::mutex
    #include <map>              // std::map

namespace xnote::search::complete { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M5-5B.md section 4. Thread safe; `open` names one open of the base (its worker), so a base opened again starts empty
class Recents {
    private:
        struct List {
            std::uintptr_t open = 0;
            std::vector<std::string> items;
        };
        mutable std::mutex _lock;
        std::map<std::string, List> _bases;

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static std::vector<std::string> check(const std::vector<std::string>& items); // ApiBadRequest (count, size, control character); duplicates dropped, order kept

        _hot _nodiscard std::vector<std::string> get(const std::string& base, const std::uintptr_t open) const;
        _hot void put(const std::string& base, const std::uintptr_t open, const std::vector<std::string>& items); // items already checked
        _cold void forget(const std::string& base); // the base was locked or closed
        _cold void clear(void); // panic, wipe, end

        // ------------ Operator ---------- //
        Recents& operator=(const Recents& other) = delete;
        Recents& operator=(Recents&& other) = delete;

        // ---------- Constructor --------- //
        Recents() = default;
        Recents(const Recents& other) = delete;
        Recents(Recents&& other) = delete;

        // ----------- Destructor --------- //
        ~Recents();
};

} // namespace end

#endif /* RECENTS_H */
