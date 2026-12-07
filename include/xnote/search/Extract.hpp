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
##  @file Extract.hpp

File Description:
##  What the search indexes: the allow list of kinds and the six fields of each language view of a record
\**************************************************************/

#ifndef EXTRACT_H
    #define EXTRACT_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _nodiscard
    #include "SearchType.hpp"  // xnote::search::Doc
    #include <string_view>     // std::string_view
    #include <string>          // std::string
    #include <vector>          // std::vector

namespace xnote::search { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M5-5A.md section 1. A kind missing from the allow list is never indexed (no secret can leak in)
class Extract {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static bool indexed(const std::string_view kind); // in the allow list
        _hot _nodiscard static std::vector<std::string> kinds(void); // the allow list
        _hot _nodiscard static std::vector<xnote::search::Doc> rows(const std::string_view kind, const std::string_view id, const std::string_view data, const std::string_view parent); // one Doc per language, the fields as written; parent = the table of a row ("" otherwise); [] when not indexed or not JSON
        _hot _nodiscard static std::vector<std::string> tags(const std::string_view kind, const std::string_view data, const std::string_view parent); // the tags of the record as written (select / person cells of a row)
        _hot _nodiscard static std::string fieldName(const std::size_t field); // title, alias, tags, heading, meta, body

        // ------------ Operator ---------- //
        Extract& operator=(const Extract& other) = delete;
        Extract& operator=(Extract&& other) = delete;

        // ---------- Constructor --------- //
        Extract() = delete;

        Extract(const Extract& other) = delete;
        Extract(Extract&& other) = delete;

        // ----------- Destructor --------- //
        ~Extract() = delete;
};

} // namespace end
#endif /* EXTRACT_H */
