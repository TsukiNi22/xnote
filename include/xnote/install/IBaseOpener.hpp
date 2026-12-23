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
##  @file IBaseOpener.hpp

File Description:
##  Interface between the picker and the bases: probe, create, unlock, open, lock (core::BaseOpener implements it over storage)
\**************************************************************/

#ifndef IBASEOPENER_H
    #define IBASEOPENER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                  // _cold, _nodiscard
    #include "../crypto/SecureBuffer.hpp"       // xnote::crypto::SecureBuffer
    #include "InstallType.hpp"                  // BaseEntry, CreateSpec, OpenedBase, UnlockOutcome
    #include <filesystem>                       // std::filesystem::path
    #include <optional>                         // std::optional
    #include <string>                           // std::string

namespace xnote::install { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Implemented by the real storage (Open bases and sealed bases) and by a fake in the tests. Every call blocks until done
// and throws libutils exceptions. A returned IRecordStore stays valid until the opener is destroyed: after lock() its
// calls throw StorageBaseClosed, so a request that still holds it never touches freed memory.
class IBaseOpener {
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard virtual std::optional<xnote::install::BaseEntry> probe(const std::filesystem::path& folder) const = 0; // clear part only, never decrypts; id and folder left empty; nullopt = not a base
        _cold virtual xnote::install::OpenedBase create(const std::filesystem::path& folder, const xnote::install::CreateSpec& spec, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress) = 0; // the folder exists and is empty; StorageBaseExists, StorageIo; the new base is unlocked
        _cold virtual xnote::install::UnlockOutcome unlock(const xnote::install::BaseEntry& entry, const xnote::crypto::SecureBuffer& passphrase, const bool readOnly) = 0; // Argon2id: slow; a wrong passphrase is an outcome, not an exception (the real or the duress one open alike)
        _cold virtual xnote::install::OpenedBase open(const xnote::install::BaseEntry& entry, const bool readOnly) = 0; // an Open base (level 0 or 2): no passphrase; StorageBaseLocked when another process holds it
        _cold virtual void lock(const xnote::install::BaseEntry& entry) = 0; // stop the writes, save, zero, close; StorageIo when the last save failed (the base is locked anyway)

        _cold virtual void setListing(const xnote::install::BaseEntry& entry, const std::string& alias, const std::string& displayName, const int maxFailures) = 0; // the clear fields of an unlocked sealed base, written with its next save; ApiBaseLocked (not unlocked here), StorageNotSealed, StorageReadOnly, StorageInvalidSpec
        _cold virtual void wipe(const xnote::install::BaseEntry& entry) = 0; // panic: zero and close at once, no final save (at most the last 250 ms of writes are lost)

        // ------------ Operator ---------- //
        IBaseOpener& operator=(const IBaseOpener& other) = delete;
        IBaseOpener& operator=(IBaseOpener&& other) = delete;

        // ---------- Constructor --------- //
        IBaseOpener() = default;

        IBaseOpener(const IBaseOpener& other) = delete;
        IBaseOpener(IBaseOpener&& other) = delete;

        // ----------- Destructor --------- //
        virtual ~IBaseOpener() = default;
};

} // namespace end
#endif /* IBASEOPENER_H */
