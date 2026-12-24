/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Reader.hpp

File Description:
##  The cleaned reader: a page reduced to safe text markup
\**************************************************************/

#ifndef READER_H
    #define READER_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include <string_view>     // std::string_view
    #include <cstddef>         // std::size_t
    #include <string>          // std::string

namespace xnote::links { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct Page {
    std::string title;
    std::string description;
    std::string site;
    std::string html; // allowed tags only, every text escaped, no script, no picture, no style, no other attribute than href
    std::size_t removed = 0; // scripts, frames, pictures, ads and trackers left out
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard xnote::links::Page readPage(const std::string_view html, const std::string_view address); // address: base of the relative links

} // namespace end
#endif /* READER_H */
