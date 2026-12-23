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
##  @file GraphBuilder.hpp
File Description:
##  Builds the graph of a base from its records and its edges, then applies a query (filters, around a node, categories only, limit)
\**************************************************************/
#ifndef GRAPHBUILDER_H
    #define GRAPHBUILDER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>  // _hot, _cold, _nodiscard
    #include "IGraphSource.hpp" // xnote::graph::IGraphSource
    #include "GraphType.hpp"    // xnote::graph::Graph, Query
    #include "IProvider.hpp"    // xnote::graph::IProvider
    #include <memory>           // std::unique_ptr
    #include <string>           // std::string
    #include <vector>           // std::vector

namespace xnote::graph { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Mode-neutral: the providers of the mode run first, then the edges table. The Profiler adds its providers (M7) with add()
class GraphBuilder {
    private:
        std::vector<std::unique_ptr<xnote::graph::IProvider>> _providers;

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard xnote::graph::Graph build(const xnote::graph::IGraphSource& source, const std::string& mode, const xnote::graph::Query& query) const; // GraphInvalidQuery, GraphNodeNotFound

        // ------------ Function ---------- //
        _cold inline void add(std::unique_ptr<xnote::graph::IProvider> provider) {this->_providers.push_back(std::move(provider));}; // runs after the ones already added

        // ------------ Operator ---------- //
        GraphBuilder& operator=(const GraphBuilder& other) = delete;
        GraphBuilder& operator=(GraphBuilder&& other) = delete;

        // ---------- Constructor --------- //
        GraphBuilder(const std::string& mode); // the providers of a mode: notebook has its own, the others only the edges table

        GraphBuilder(const GraphBuilder& other) = delete;
        GraphBuilder(GraphBuilder&& other) = delete;

        // ----------- Destructor --------- //
        ~GraphBuilder() = default;
};

} // namespace end

#endif /* GRAPHBUILDER_H */
