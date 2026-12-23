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
##  @file Page.hpp

File Description:
##  Reads of the JSON of a page or a journal entry: titles, texts by language, links
\**************************************************************/

#ifndef PAGE_H
    #define PAGE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                 // _cold, _hot, _nodiscard
    #include "xnote/notebook/NotebookType.hpp" // xnote::notebook::Link
    #include <string_view>                     // std::string_view
    #include <cstdint>                         // std::int64_t
    #include <string>                          // std::string
    #include <vector>                          // std::vector

namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Reads of a stored record (already normalized by Check); an unreadable JSON gives an empty result
class Page {
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static std::string string(const std::string_view json, const std::string_view key); // a top level text, empty when missing
        _hot _nodiscard static std::string lang(const std::string_view json); // source language, "en" by default
        _hot _nodiscard static std::vector<std::string> titles(const std::string_view json); // title of the source and of each translation, without doubles
        _hot _nodiscard static std::vector<std::string> bodies(const std::string_view json, const std::string_view key = "body"); // the member (body, note, notes, desc) of the source and of each translation
        _hot _nodiscard static std::vector<xnote::notebook::Link> links(const std::string_view json, const std::string_view key = "body"); // [[links]] of every text of that member, up to Limits::links
        _hot _nodiscard static std::int64_t integer(const std::string_view json, const std::string_view key, const std::int64_t fallback); // a top level integer
        _hot _nodiscard static bool boolean(const std::string_view json, const std::string_view key); // a top level true
        _hot _nodiscard static std::vector<std::string> list(const std::string_view json, const std::string_view key); // the texts of a top level list
        _hot _nodiscard static std::string localized(const std::string_view json, const std::string_view key, const std::string_view lang); // a text or an object by language: the text in lang, else en, else the first one
        _hot _nodiscard static std::string text(const std::string_view json, const std::string_view lang, const bool title); // title or body in a language, the source one when it is missing

        // ------------ Operator ---------- //
        Page& operator=(const Page& other) = delete;
        Page& operator=(Page&& other) = delete;

        // ---------- Constructor --------- //
        Page() = delete;
        Page(const Page& other) = delete;
        Page(Page&& other) = delete;

        // ----------- Destructor --------- //
        ~Page() = default;
};

} // namespace end
#endif /* PAGE_H */
