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
##  @file IWorkerAccess.hpp
File Description:
##  The base worker behind a record store: the graph, history and purge routes run their jobs on it
\**************************************************************/
#ifndef IWORKERACCESS_H
    #define IWORKERACCESS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _hot, _nodiscard
    #include "../storage/BaseWorker.hpp"    // xnote::storage::BaseWorker

namespace xnote::api { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Implemented by the stores that sit on a BaseWorker (core::BaseStore, api::WorkerStore); a fake store does not have it
class IWorkerAccess {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard virtual xnote::storage::BaseWorker& getWorker(void) const = 0; // valid as long as the store

        // ------------ Operator ---------- //
        IWorkerAccess& operator=(const IWorkerAccess& other) = delete;
        IWorkerAccess& operator=(IWorkerAccess&& other) = delete;

        // ---------- Constructor --------- //
        IWorkerAccess() = default;

        IWorkerAccess(const IWorkerAccess& other) = delete;
        IWorkerAccess(IWorkerAccess&& other) = delete;

        // ----------- Destructor --------- //
        virtual ~IWorkerAccess() = default;
};

} // namespace end

#endif /* IWORKERACCESS_H */
