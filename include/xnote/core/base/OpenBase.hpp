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
##  @file OpenBase.hpp

File Description:
##  The base of this run: opened from the command line or generated for --demo, with its worker and its store
\**************************************************************/

#ifndef OPENBASE_H
    #define OPENBASE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                     // _cold, _nodiscard
    #include "../../storage/blobs/BlobService.hpp" // xnote::storage::blobs::BlobService
    #include "../../storage/blobs/BlobStore.hpp"   // xnote::storage::blobs::BlobStore
    #include "../../storage/BaseWorker.hpp"        // xnote::storage::BaseWorker
    #include "../../api/IRecordStore.hpp"          // xnote::api::IRecordStore
    #include "../../api/ApiType.hpp"               // xnote::api::BaseInfo
    #include "../CoreType.hpp"                     // xnote::core::Options
    #include "BaseStore.hpp"                       // xnote::core::BaseStore
    #include <filesystem>                          // std::filesystem::path
    #include <memory>                              // std::unique_ptr

namespace xnote::core { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// One open base for the length of a run. Options::base: its folder, created (a Notebook base) when it is missing or empty;
// Options::demo: a temporary Notebook base filled with fake data, deleted with the object (never both, none is an error)
class OpenBase {
    private:
        std::filesystem::path _temporary; // folder of the demo base (empty = a real base)
        std::unique_ptr<xnote::storage::BaseWorker> _worker;
        std::unique_ptr<xnote::core::BaseStore> _store;
        std::unique_ptr<xnote::storage::blobs::BlobStore> _blobStore; // an Open base: the files are plain
        std::unique_ptr<xnote::storage::blobs::BlobService> _blobs; // the blob routes of the base
        xnote::api::BaseInfo _info;
        // ---------- Pre-Function -------- //
        _cold void open_(const xnote::core::Options& options); // the whole opening, undone by the constructor when it throws
        _cold void close_(void) noexcept; // store, worker (the base is closed), then the demo folder
    public:
        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline const xnote::api::BaseInfo& getInfo(void) const       {return this->_info;};
        _cold _nodiscard inline xnote::api::IRecordStore& getStore(void)              {return *this->_store;};
        _cold _nodiscard inline xnote::storage::blobs::BlobService& getBlobs(void)    {return *this->_blobs;};
        _cold _nodiscard inline xnote::storage::BaseWorker& getWorker(void)           {return *this->_worker;};
        _cold _nodiscard inline const std::filesystem::path& getTemporary(void) const {return this->_temporary;};
        // ------------ Operator ---------- //
        OpenBase& operator=(const OpenBase& other) = delete;
        OpenBase& operator=(OpenBase&& other) = delete;
        // ---------- Constructor --------- //
        explicit OpenBase(const xnote::core::Options& options); // InvalidArgument without a base nor --demo, the storage codes of the opening (StorageBaseLocked...)
        OpenBase(const OpenBase& other) = delete;
        OpenBase(OpenBase&& other) = delete;
        // ----------- Destructor --------- //
        ~OpenBase() noexcept; // close_
};

} // namespace end

#endif /* OPENBASE_H */
