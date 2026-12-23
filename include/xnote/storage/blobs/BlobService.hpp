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
##  @file BlobService.hpp

File Description:
##  Blobs of one open base for the API: upload with dedup, info, ranged read, delete, sweep
\**************************************************************/

#ifndef BLOBSERVICE_H
    #define BLOBSERVICE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _hot, _cold, _nodiscard
    #include "../../crypto/CryptoType.hpp"  // xnote::crypto::ByteSink
    #include "../BaseWorker.hpp"            // xnote::storage::BaseWorker
    #include "BlobStore.hpp"                // xnote::storage::blobs::BlobStore
    #include "BlobType.hpp"                 // xnote::storage::blobs::Blob, ByteRange, BodyPump
    #include <string_view>                  // std::string_view
    #include <cstdint>                      // std::uint64_t
    #include <chrono>                       // std::chrono::seconds

namespace xnote::storage::blobs { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct UploadResult {
    xnote::storage::blobs::Blob blob;
    bool reused = false; // the same content was already in the base: its id, nothing new on disk
};

//----------------------------------------------------------------//
/* CLASS */

// Table (on the worker) and files (BlobStore, on the calling thread) together. The order of an upload: file complete as
// <id>.part, row inserted by the worker (a dedup hit discards the file), then <id>.part published. A crash leaves a part file or a published file without a row: the sweep
// of the next open removes it after the grace. Writes refuse a read-only base (StorageReadOnly) before any byte is read
class BlobService {
    private:
        xnote::storage::BaseWorker& _worker;
        xnote::storage::blobs::BlobStore& _store;
        std::chrono::seconds _timeout;

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard xnote::storage::blobs::UploadResult upload(const std::string_view declared, const std::uint64_t length, const xnote::storage::blobs::BodyPump& pump); // StorageReadOnly, StorageBlobTooLarge, StorageBlobMime, StorageBlobBusy, StorageNoSpace, StorageBaseClosed, StorageIo
        _hot _nodiscard xnote::storage::blobs::Blob info(const std::string_view id) const; // StorageBlobNotFound (unknown or not a valid id)
        _hot void remove(const std::string_view id); // StorageReadOnly, StorageBlobNotFound, StorageBlobInUse (a live record uses it); the row, then the file
        _cold _nodiscard xnote::storage::blobs::SweepResult sweep(void); // BlobTable::unused removed (row, then file), then BlobStore::sweep over the files; at open and after a purge (4.D's purge calls it). The result counts rows only, never files of the folder
        _hot _nodiscard xnote::storage::blobs::Usage usage(void) const; // the rows of the region

        // ------------ Function ---------- //
        _hot inline void read(const xnote::storage::blobs::Blob& blob, const xnote::storage::blobs::ByteRange range, const xnote::crypto::ByteSink& sink) const {this->_store.read(blob, range, sink);};

        // ------------ Operator ---------- //
        BlobService& operator=(const BlobService& other) = delete;
        BlobService& operator=(BlobService&& other) = delete;

        // ---------- Constructor --------- //
        BlobService(xnote::storage::BaseWorker& worker, xnote::storage::blobs::BlobStore& store, const std::chrono::seconds timeout = std::chrono::seconds(15)): _worker{worker}, _store{store}, _timeout{timeout} { /* Nothing */ }; // both outlive the service
        BlobService(const BlobService& other) = delete;
        BlobService(BlobService&& other) = delete;

        // ----------- Destructor --------- //
        ~BlobService() = default;
};

} // namespace end
#endif /* BLOBSERVICE_H */
