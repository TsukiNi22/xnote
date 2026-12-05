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
##  @file NotebookProvider.hpp
File Description:
##  Notebook nodes: pages (page, orphan, missing), journal entries, sections, tags and the media the pages embed
\**************************************************************/
#ifndef NOTEBOOKPROVIDER_H
    #define NOTEBOOKPROVIDER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot
    #include "IProvider.hpp"   // xnote::graph::IProvider

namespace xnote::graph { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Layers: pages, journal and missing 0, sections 1, tags and media 2 (the POC graph)
class NotebookProvider final: public xnote::graph::IProvider {
    public:
        // ---------- Pre-Function -------- //
        _hot void provide(xnote::graph::Model& model) const override;

        // ------------ Operator ---------- //
        NotebookProvider& operator=(const NotebookProvider& other) = delete;
        NotebookProvider& operator=(NotebookProvider&& other) = delete;

        // ---------- Constructor --------- //
        NotebookProvider() = default;

        NotebookProvider(const NotebookProvider& other) = delete;
        NotebookProvider(NotebookProvider&& other) = delete;

        // ----------- Destructor --------- //
        ~NotebookProvider() override = default;
};

} // namespace end

#endif /* NOTEBOOKPROVIDER_H */
