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
##  @file Links.hpp

File Description:
##  [[links]] of a Markdown body and the folding of titles
\**************************************************************/

#ifndef LINKS_H
    #define LINKS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                 // _cold, _hot, _nodiscard
    #include "xnote/notebook/NotebookType.hpp" // xnote::notebook::Link
    #include <string_view>                     // std::string_view
    #include <string>                          // std::string
    #include <vector>                          // std::vector

namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Reads the [[target]], [[target#heading]] and [[target|alias]] of a body (code spans and fences left alone)
class Links {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static std::vector<xnote::notebook::Link> parse(const std::string_view body, const std::size_t max = xnote::notebook::Limits::links); // in order, duplicates kept
        _hot _nodiscard static std::string fold(const std::string_view text); // trimmed, spaces collapsed, ASCII lower case: the key of a title

        _hot _nodiscard static std::string slug(const std::string_view text); // fold() as a storage id (a-z, 0-9, . _ -; at most 128 bytes): the edge target of a title no page has yet

        // ------------ Operator ---------- //
        Links& operator=(const Links& other) = delete;
        Links& operator=(Links&& other) = delete;

        // ---------- Constructor --------- //
        Links() = delete;
        Links(const Links& other) = delete;
        Links(Links&& other) = delete;

        // ----------- Destructor --------- //
        ~Links() = default;
};

} // namespace end
#endif /* LINKS_H */
