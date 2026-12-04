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
##  @file Notebook.hpp

File Description:
##  Notebook mode: its record kinds and its service (pages, links, journal...)
\**************************************************************/

#ifndef NOTEBOOK_H
    #define NOTEBOOK_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <string_view>     // std::string_view
    #include <vector>          // std::vector

namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Service of the Notebook mode, on the records of an open base (ROADMAP task 1.E)
class Notebook {
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static const std::vector<std::string_view>& kinds(void); // record kinds of the mode (ARCHITECTURE section 6)

        // ------------ Operator ---------- //
        Notebook& operator=(const Notebook& other) = delete;
        Notebook& operator=(Notebook&& other) = delete;

        // ---------- Constructor --------- //
        Notebook() = default;
        Notebook(const Notebook& other) = delete;
        Notebook(Notebook&& other) = delete;

        // ----------- Destructor --------- //
        ~Notebook() = default;
};

} // namespace end
#endif /* NOTEBOOK_H */
