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
##  @file EdgeProvider.hpp
File Description:
##  The edges table as graph edges: nodes for the other kinds that an edge touches, a missing node for a link to a page that does not exist
\**************************************************************/
#ifndef EDGEPROVIDER_H
    #define EDGEPROVIDER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot
    #include "IProvider.hpp"   // xnote::graph::IProvider

namespace xnote::graph { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Runs after the providers of the mode: a kind without a provider gets a node only when an edge touches one of its records
class EdgeProvider final: public xnote::graph::IProvider {
    public:
        // ---------- Pre-Function -------- //
        _hot void provide(xnote::graph::Model& model) const override;

        // ------------ Operator ---------- //
        EdgeProvider& operator=(const EdgeProvider& other) = delete;
        EdgeProvider& operator=(EdgeProvider&& other) = delete;

        // ---------- Constructor --------- //
        EdgeProvider() = default;

        EdgeProvider(const EdgeProvider& other) = delete;
        EdgeProvider(EdgeProvider&& other) = delete;

        // ----------- Destructor --------- //
        ~EdgeProvider() override = default;
};

} // namespace end

#endif /* EDGEPROVIDER_H */
