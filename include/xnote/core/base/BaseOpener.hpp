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
##  @file BaseOpener.hpp

File Description:
##  The real IBaseOpener: Open and sealed bases over the storage workers, with the stores the API writes to
\**************************************************************/

#ifndef BASEOPENER_H
    #define BASEOPENER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _cold, _nodiscard
    #define _Attribute
    #include "../../storage/blobs/BlobService.hpp" // xnote::storage::blobs::BlobService, BlobStore
    #include "../../install/IBaseOpener.hpp"       // xnote::install::IBaseOpener
    #include "../../install/InstallType.hpp"       // BaseEntry, CreateSpec, OpenedBase, UnlockOutcome
    #include "../../crypto/SecureBuffer.hpp"       // xnote::crypto::SecureBuffer
    #include "../../storage/BaseWorker.hpp"        // xnote::storage::BaseWorker
    #include "../../crypto/CryptoType.hpp"         // xnote::crypto::Argon2Params
    #include "BaseStore.hpp"                       // xnote::core::BaseStore
    #include <filesystem>                          // std::filesystem::path
    #include <optional>                            // std::optional
    #include <memory>                              // std::unique_ptr
    #include <string>                              // std::string
    #include <vector>                              // std::vector
    #include <mutex>                               // std::mutex
    #include <map>                                 // std::map

namespace xnote::core { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Thread safe. A base unlocked here lives as a worker and its store, by folder. A locked or wiped base keeps its (closed)
// store until the opener ends, so a request that still holds it gets StorageBaseClosed and never a freed pointer
class BaseOpener final: public xnote::install::IBaseOpener {
    private:
        struct Live {
            std::unique_ptr<xnote::storage::BaseWorker> worker;
            std::unique_ptr<xnote::core::BaseStore> store; // after the worker: it ends first
            std::unique_ptr<xnote::storage::blobs::BlobStore> blobStore; // the blob files and keys (M4); closed before the worker locks
            std::unique_ptr<xnote::storage::blobs::BlobService> blobs; // after the store: it ends first
        };

        xnote::crypto::Argon2Params _params; // cost of the key derivation of a new sealed base (the defaults of crypto; lower only in the tests)
        std::mutex _lock; // the two members below
        std::map<std::string, xnote::core::BaseOpener::Live> _live; // unlocked, by folder
        std::vector<xnote::core::BaseOpener::Live> _retired; // locked or wiped: closed, kept for the late requests (the last ones only)

        // ---------- Pre-Function -------- //
        /* tools */
        _cold _nodiscard xnote::install::OpenedBase adopt_(const std::filesystem::path& folder, std::unique_ptr<xnote::storage::BaseWorker> worker); // keep the worker and its store, describe the base
        _cold _nodiscard bool retire_(const std::filesystem::path& folder, xnote::core::BaseOpener::Live& taken); // out of _live into taken (false: not unlocked here)
        _cold void keep_(xnote::core::BaseOpener::Live live); // into _retired

    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard std::optional<xnote::install::BaseEntry> probe(const std::filesystem::path& folder) const override;
        _cold xnote::install::OpenedBase create(const std::filesystem::path& folder, const xnote::install::CreateSpec& spec, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress) override;
        _cold xnote::install::UnlockOutcome unlock(const xnote::install::BaseEntry& entry, const xnote::crypto::SecureBuffer& passphrase, const bool readOnly) override;
        _cold void lock(const xnote::install::BaseEntry& entry) override;
        _cold void setListing(const xnote::install::BaseEntry& entry, const std::string& alias, const std::string& displayName, const int maxFailures) override;
        _cold void wipe(const xnote::install::BaseEntry& entry) override;

        // ------------ Function ---------- //
        _cold xnote::install::OpenedBase open(const xnote::install::BaseEntry& entry, const bool readOnly) override {return this->adopt_(entry.folder, std::make_unique<xnote::storage::BaseWorker>(entry.folder, readOnly));};

        // ------------ Operator ---------- //
        BaseOpener& operator=(const BaseOpener& other) = delete;
        BaseOpener& operator=(BaseOpener&& other) = delete;

        // ---------- Constructor --------- //
        explicit BaseOpener(const xnote::crypto::Argon2Params params = {}): _params{params} { /* Nothing */ };
        BaseOpener(const BaseOpener& other) = delete;
        BaseOpener(BaseOpener&& other) = delete;

        // ----------- Destructor --------- //
        ~BaseOpener() noexcept override; // every base still unlocked is stopped (a sealed one saves first)
};

} // namespace end

#endif /* BASEOPENER_H */
