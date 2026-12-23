/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file Starter.hpp

File Description:
##  The templates every new Notebook base starts with
\**************************************************************/
#ifndef STARTER_H
    #define STARTER_H
    //----------------------------------------------------------------//
    /* INCLUDE */
    /* type */
    #define _Attribute
    #include <utils/utils.hpp>             // _cold
    #include "xnote/notebook/Notebook.hpp" // xnote::notebook::Notebook
namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */
// The 6 templates of the POC (blank, meeting, decision, book, person, weekly) and a journal one: written once, when a Notebook base is created
class Starter {
    public:
        // ---------- Pre-Function -------- //
        _cold static void seed(xnote::notebook::Notebook& notebook); // a template that exists is left as it is; StorageConflict is not raised

        // ------------ Operator ---------- //
        Starter& operator=(const Starter& other) = delete;
        Starter& operator=(Starter&& other) = delete;

        // ---------- Constructor --------- //
        Starter() = delete;
        Starter(const Starter& other) = delete;
        Starter(Starter&& other) = delete;

        // ----------- Destructor --------- //
        ~Starter() = default;
};
} // namespace end
#endif /* STARTER_H */
