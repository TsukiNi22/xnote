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
##  @file SealedFile.hpp

File Description:
##  One sealed base file: probe, create, unlock, counter, save, destroy
\**************************************************************/

#ifndef SEALEDFILE_H
    #define SEALEDFILE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _hot, _nodiscard
    #include "../../crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include "SealedType.hpp"                // xnote::storage::sealed::Header, CreateSpec, UnlockResult, Counter
    #include <filesystem>                    // std::filesystem::path
    #include <cstdint>                       // std::uint8_t
    #include <cstddef>                       // std::size_t
    #include <span>                          // std::span

namespace xnote::storage::sealed { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// <folder>/base.xnote of a sealed base (format in docs/dev/ARCHITECTURE.md, section 4 "Sealed base"). The caller holds
// <folder>/.lock for the whole life of the object: no other core writes the file. Once created or unlocked, it keeps
// the data key and the slot of its region for the saves; close() wipes them
class SealedFile {
    private:
        std::filesystem::path _folder;
        xnote::storage::sealed::Header _header; // as read or written last
        xnote::crypto::SecureBuffer _key; // data key of the open region, empty = closed
        std::size_t _slot = 0; // slot and region of the open base (never logged, never sent)
        bool _wiped = false; // a wipe slot opened: the other region becomes random bytes at the next save
        // ---------- Pre-Function -------- //
        void readHeader_(void); // _header from the file, every limit checked, nothing written (StorageBaseNotFound, StorageBaseInvalid, StorageSchemaTooNew)
        void writeCounter_(const xnote::storage::sealed::Counter& counter); // the older record in place, then fsync (StorageIo)
        void overwriteSlots_(const std::filesystem::path& file, const bool both) noexcept; // random bytes over the other slot (or both) and a new check, in place, fsync; a missing file is skipped
        void destroy_(void) noexcept; // both slots of every copy overwritten, then the files and the folder removed
        _nodiscard xnote::crypto::SecureBuffer readRegion_(void); // region _slot through EnvelopeReader, then N checked and the padding dropped (StorageBaseInvalid, StorageTooLarge)
        void write_(const std::span<const std::uint8_t> image, const std::span<const std::uint8_t> other); // base.xnote.tmp, fsync, rename over base.xnote, folder fsync; other empty = copy the other region from base.xnote (StorageIo)
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static xnote::storage::sealed::Header probe(const std::filesystem::path& folder); // clear part only (listing), never decrypts, never writes
        _cold void create(const xnote::storage::sealed::CreateSpec& spec, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress, const std::span<const std::uint8_t> image, const std::span<const std::uint8_t> other); // new file: the real slot at a random position, other = the empty base of the duress slot (ignored without duress); the base stays open (StorageBaseExists, StorageInvalidSpec, StorageIo)
        _cold _nodiscard xnote::storage::sealed::UnlockResult unlock(const xnote::crypto::SecureBuffer& passphrase, xnote::crypto::SecureBuffer& image); // counter written before the KDF; Opened fills image (real or duress alike), a wipe slot destroys the other one first (StorageBaseInvalid, StorageIo)
        _hot void save(const std::span<const std::uint8_t> image); // new envelope of the open region, the other one copied (StorageBaseClosed, StorageTooLarge, StorageIo)
        _cold void close(void) noexcept; // wipe the key, keep the file
        _cold void rewriteClear(const xnote::storage::sealed::Header& clear); // mode, level, maxFailures, alias, display name from the encrypted meta, written at the next save
        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline const std::filesystem::path& getFolder(void) const              {return this->_folder;};
        _cold _nodiscard inline const xnote::storage::sealed::Header& getHeader(void) const     {return this->_header;};
        _cold _nodiscard inline bool isOpen(void) const                                         {return !this->_key.empty();};
        // ------------ Operator ---------- //
        SealedFile& operator=(const SealedFile& other) = delete;
        SealedFile& operator=(SealedFile&& other) = delete;
        // ---------- Constructor --------- //
        SealedFile(const std::filesystem::path& folder): _folder{folder} { /* Nothing */ }; // nothing read yet
        SealedFile(const SealedFile& other) = delete;
        SealedFile(SealedFile&& other) = delete;
        // ----------- Destructor --------- //
        ~SealedFile() noexcept; // close
};

} // namespace end

#endif /* SEALEDFILE_H */
