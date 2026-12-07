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
##  @file Functions.hpp

File Description:
##  SQL functions of the search triggers (xn_search_doc, xn_search_diff), on every connection of the process
\**************************************************************/

#ifndef FUNCTIONS_H
    #define FUNCTIONS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include "SearchType.hpp"  // xnote::search::Doc
    #include <string_view>     // std::string_view
    #include <string>          // std::string
    #include <vector>          // std::vector

namespace xnote::search { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M5-5A.md section 2.2. Registered with sqlite3_auto_extension before main (after the zeroing allocator)
class Functions {
    public:
        // ---------- Pre-Function -------- //
        _cold static void install(void); // idempotent; StorageAllocator / StorageSql when SQLite refuses
        _hot _nodiscard static std::string doc(const std::string_view kind, const std::string_view id, const std::string_view data, const bool deleted, const std::string_view parent); // JSON rows of xn_search_doc
        _hot _nodiscard static std::string diff(const std::vector<xnote::search::Doc>& before, const std::vector<xnote::search::Doc>& after); // JSON [[term, delta, phon]] of xn_search_diff

        // ------------ Operator ---------- //
        Functions& operator=(const Functions& other) = delete;
        Functions& operator=(Functions&& other) = delete;

        // ---------- Constructor --------- //
        Functions() = delete;

        Functions(const Functions& other) = delete;
        Functions(Functions&& other) = delete;

        // ----------- Destructor --------- //
        ~Functions() = delete;
};

} // namespace end
#endif /* FUNCTIONS_H */
