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
##  @file IGraphSource.hpp
File Description:
##  What the graph reads: the live records of a kind and the edges table (a Repository, or a fake in tests)
\**************************************************************/
#ifndef IGRAPHSOURCE_H
    #define IGRAPHSOURCE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>            // _hot, _nodiscard
    #include "../storage/StorageType.hpp" // xnote::storage::Record, Edge
    #include <string>                     // std::string
    #include <vector>                     // std::vector

namespace xnote::graph { // namespace start

//----------------------------------------------------------------//
/* CLASS */

class IGraphSource {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard virtual std::vector<xnote::storage::Record> records(const std::string& kind) const = 0; // the live records of a kind, creation order
        _hot _nodiscard virtual std::vector<xnote::storage::Edge> edges(void) const = 0; // every edge of the base

        // ------------ Operator ---------- //
        IGraphSource& operator=(const IGraphSource& other) = delete;
        IGraphSource& operator=(IGraphSource&& other) = delete;

        // ---------- Constructor --------- //
        IGraphSource() = default;

        IGraphSource(const IGraphSource& other) = delete;
        IGraphSource(IGraphSource&& other) = delete;

        // ----------- Destructor --------- //
        virtual ~IGraphSource() = default;
};

} // namespace end

#endif /* IGRAPHSOURCE_H */
