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
##  @file BlobStore.hpp

File Description:
##  The blobs folder of one open base: uploads, ranged reads, erase, orphan sweep, key wipe
\**************************************************************/

#ifndef BLOBSTORE_H
    #define BLOBSTORE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _hot, _cold, _nodiscard
    #include "../../crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include "../../crypto/CryptoType.hpp"   // xnote::crypto::ByteSink
    #include "BlobUpload.hpp"                // xnote::storage::blobs::BlobUpload
    #include "BlobType.hpp"                  // xnote::storage::blobs::Blob, Draft, ByteRange
    #include <shared_mutex>                  // std::shared_mutex
    #include <string_view>                   // std::string_view
    #include <filesystem>                    // std::filesystem::path
    #include <cstdint>                       // std::uint64_t
    #include <cstddef>                       // std::size_t
    #include <atomic>                        // std::atomic
    #include <memory>                        // std::shared_ptr
    #include <string>                        // std::string
    #include <set>                           // std::set

namespace xnote::storage::blobs { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Files only (the table is BlobTable). One per open base, shared by the request threads; it never touches the base worker.
// Sealed base: it holds the blob root key (hkdf(region data key, {}, LABEL_ROOT)) and the dedup key, never the data key;
// each blob key is derived when a read window or an upload starts and dies with it. close() (lock, panic, wipe) takes the
// lock for writing, so it waits for the record being decrypted (1 MiB) at most, wipes both keys, and every later or
// running call ends with StorageBaseClosed (a download in progress is cut: the bytes already sent were authenticated)
class BlobStore {
    private:
        std::filesystem::path _folder; // the base folder (the files are in <folder>/blobs)
        bool _sealed = false;
        bool _padded = false; // Padme padding of the blobs: a sealed base of level 3
        bool _overwrite = false; // erase overwrites first: level above 0 (encrypted or sensitive)
        xnote::crypto::SecureBuffer _root; // blob root key, empty on an Open base or once closed
        xnote::crypto::SecureBuffer _dedup; // dedup key
        std::atomic<bool> _closed = false;
        std::atomic<std::size_t> _uploads = 0; // uploads in progress (MAX_UPLOADS)
        mutable std::shared_mutex _lock; // shared: a read window or an upload start, unique: close

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard std::shared_ptr<xnote::storage::blobs::BlobUpload> begin(const std::string_view declared, const std::uint64_t length); // StorageBlobBusy, StorageBaseClosed, and the errors of the BlobUpload constructor; the shared_ptr frees the slot
        _hot void publish(const xnote::storage::blobs::Draft& draft); // <id>.part -> <id> (replace, Windows: MOVEFILE_WRITE_THROUGH), then fsync of the folder; StorageIo
        _hot void discard(const xnote::storage::blobs::Draft& draft) noexcept; // erase the part or the published file (a dedup hit, a row that failed)
        _hot void read(const xnote::storage::blobs::Blob& blob, const xnote::storage::blobs::ByteRange range, const xnote::crypto::ByteSink& sink); // one record (1 MiB) at a time: decrypted under the shared lock with a key derived for it and the closed flag checked, the sink called after the lock is released; StorageBlobDamaged, StorageBlobRange, StorageBaseClosed
        _cold bool erase(const std::string_view id) noexcept; // the file of this id (BlobFile::erase, overwrite per _overwrite); true when gone
        _cold void sweep(const std::set<std::string>& known); // (rows are BlobService's: this is the files only) at the base's open: <id>.part files and files whose id is not in `known`, older than ORPHAN_GRACE_SECONDS (mtime). Open base: removed. Sealed base: a file is removed only when its first record opens under OUR key for that id (a file of the other region of a duress base does not, and stays); silent (no count of files is ever given: a number taken from the folder would tell a decoy holder about the other region)
        _cold void close(void) noexcept; // wipe the keys, refuse everything after
        _cold _nodiscard xnote::crypto::SecureBuffer blobKey(const std::string_view id) const; // sealed: hkdf(blobRoot, {}, LABEL_BLOB + id), under the shared lock (StorageBaseClosed); an empty buffer on an Open base

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline bool isSealed(void) const                          {return this->_sealed;};
        _cold _nodiscard inline bool isClosed(void) const                          {return this->_closed.load();};
        _cold _nodiscard inline const std::filesystem::path& getFolder(void) const {return this->_folder;};

        // ------------ Operator ---------- //
        BlobStore& operator=(const BlobStore& other) = delete;
        BlobStore& operator=(BlobStore&& other) = delete;

        // ---------- Constructor --------- //
        BlobStore(const std::filesystem::path& folder, const bool overwrite); // Open base: plain files; creates <folder>/blobs (0700) when missing
        BlobStore(const std::filesystem::path& folder, xnote::crypto::SecureBuffer root, xnote::crypto::SecureBuffer dedup, const bool padded); // sealed base: the two derived keys (Base::subKey), padded = level 3 (sensitive)
        BlobStore(const BlobStore& other) = delete;
        BlobStore(BlobStore&& other) = delete;

        // ----------- Destructor --------- //
        ~BlobStore() noexcept; // close
};

} // namespace end
#endif /* BLOBSTORE_H */
