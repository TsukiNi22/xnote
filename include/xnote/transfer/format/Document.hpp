/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Document.hpp

File Description:
##  PDF and graph exports
\**************************************************************/

#ifndef DOCUMENT_H
    #define DOCUMENT_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/transfer/TransferType.hpp" // xnote::transfer::Dataset, File

namespace xnote::transfer::format { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard xnote::transfer::File graphml(const xnote::transfer::Dataset& dataset); // entities are the nodes, relations the edges
_cold _nodiscard xnote::transfer::File gexf(const xnote::transfer::Dataset& dataset);
// A4 text pages in Helvetica: the characters outside Windows-1252 become '?' (a warning is added)
_cold _nodiscard xnote::transfer::File pdf(xnote::transfer::Dataset& dataset); // TransferFailure

} // namespace end
#endif /* DOCUMENT_H */
