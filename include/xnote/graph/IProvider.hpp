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
##  @file IProvider.hpp
File Description:
##  A node provider: adds the nodes and edges of some kinds of records to the model (one per mode and kind family)
\**************************************************************/
#ifndef IPROVIDER_H
    #define IPROVIDER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot
    #include "Model.hpp"       // xnote::graph::Model

namespace xnote::graph { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// The Notebook providers are in NotebookProvider; the Profiler adds its own (M7) without changing the graph shape
class IProvider {
    public:
        // ---------- Pre-Function -------- //
        _hot virtual void provide(xnote::graph::Model& model) const = 0;

        // ------------ Operator ---------- //
        IProvider& operator=(const IProvider& other) = delete;
        IProvider& operator=(IProvider&& other) = delete;

        // ---------- Constructor --------- //
        IProvider() = default;

        IProvider(const IProvider& other) = delete;
        IProvider(IProvider&& other) = delete;

        // ----------- Destructor --------- //
        virtual ~IProvider() = default;
};

} // namespace end

#endif /* IPROVIDER_H */
