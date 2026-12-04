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
##  @file Demo.hpp

File Description:
##  Fake data of the --demo mode: the Harbour Notes notebook
\**************************************************************/

#ifndef DEMO_H
    #define DEMO_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _cold, _nodiscard
    #include "xnote/notebook/Notebook.hpp"  // xnote::notebook::Notebook
    #include <string_view>                  // std::string_view
    #include <cstddef>                      // std::size_t

namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// The notebook of the demo (--demo): pages, journal, tasks, calendar, media, bookmarks, snippets, tables, templates.
// Everything is invented (*.example addresses, made up names); it is the data of web/demo, with the same ids.
class Demo {
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static std::string_view data(const std::string_view kind); // JSON array of the records of a kind, each with its "id"; empty for another kind
        _cold static std::size_t seed(xnote::notebook::Notebook& notebook); // writes every record (author "demo") on an empty base, returns the count

        // ------------ Operator ---------- //
        Demo& operator=(const Demo& other) = delete;
        Demo& operator=(Demo&& other) = delete;

        // ---------- Constructor --------- //
        Demo() = delete;
        Demo(const Demo& other) = delete;
        Demo(Demo&& other) = delete;

        // ----------- Destructor --------- //
        ~Demo() = default;
};

} // namespace end
#endif /* DEMO_H */
