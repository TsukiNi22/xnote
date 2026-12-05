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
##  @file BlobShred.hpp

File Description:
##  Out of band removal of the blobs folder of a wiped region
\**************************************************************/

#ifndef BLOBSHRED_H
    #define BLOBSHRED_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold
    #include <filesystem>      // std::filesystem::path

namespace xnote::storage::blobs { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// The `wipe` duress must answer as fast as a real unlock, whatever the number and the size of the blobs (ARCHITECTURE
// "Blobs", Wipes): start() renames <folder>/blobs to blobs.old-<random> (one atomic call), creates an empty blobs, and a thread
// overwrites and removes the renamed folder behind the answer. A crash before it ends leaves blobs.old-*: the next BlobStore
// (every open) finishes it
class BlobShred {
    public:
        // ---------- Pre-Function -------- //
        _cold static void start(const std::filesystem::path& base_folder) noexcept; // rename now, shred in a detached thread; nothing when there is no blobs folder
        _cold static void finish(const std::filesystem::path& base_folder) noexcept; // blobs.old-* left by a crash: shredded in a detached thread
        _cold static void purge(const std::filesystem::path& folder) noexcept; // every file overwritten with random bytes, flushed, removed; then the folder (synchronous, the thread's body)

        // ------------ Operator ---------- //
        BlobShred& operator=(const BlobShred& other) = delete;
        BlobShred& operator=(BlobShred&& other) = delete;

        // ---------- Constructor --------- //
        BlobShred() = delete;
        BlobShred(const BlobShred& other) = delete;
        BlobShred(BlobShred&& other) = delete;

        // ----------- Destructor --------- //
        ~BlobShred() = default;
};

} // namespace end
#endif /* BLOBSHRED_H */
