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
    #include <string_view>                   // std::string_view
    #include <filesystem>                    // std::filesystem::path
    #include <optional>                      // std::optional
    #include <cstdint>                       // std::uint8_t
    #include <cstddef>                       // std::size_t
    #include <string>                        // std::string
    #include <vector>                        // std::vector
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
        xnote::storage::sealed::Header _header; // as read or written last (clear fields: as set by setListing)
        std::vector<std::uint8_t> _raw; // header bytes as on disk
        xnote::crypto::SecureBuffer _key; // data key of the open region, empty = closed
        std::size_t _slot = 0; // slot and region of the open base (never logged, never sent)
        bool _wiped = false; // a wipe slot opened: the other region becomes random bytes at the next save
        bool _pending = false; // clear fields changed since the last save
        // ---------- Pre-Function -------- //
        void readHeader_(void); // _header from the file, every limit checked, nothing written (StorageBaseNotFound, StorageBaseInvalid, StorageSchemaTooNew)
        void writeHeader_(const std::vector<std::uint8_t>& raw); // bytes 8 to the end of the header in place, then fsync (StorageIo)
        void countTry_(const xnote::storage::sealed::Counter& next, const int max); // the counter record written before the KDF (StorageIo only with a self-destruct)
        _nodiscard std::optional<std::size_t> openSlot_(const xnote::crypto::SecureBuffer& kek, xnote::crypto::SecureBuffer& plain) const; // both slots tried, plain filled from the one that opens
        _nodiscard xnote::storage::sealed::UnlockResult refuse_(xnote::storage::sealed::UnlockResult result, const std::uint32_t failures, const int max); // wrong passphrase: the tries left, destroy_ at the last one
        void commitOpen_(xnote::crypto::SecureBuffer& kek, const xnote::crypto::SecureBuffer& key, const std::size_t opened, const bool wipe, const xnote::storage::sealed::Counter& next, const int max); // header written after a slot opened (a wipe slot resealed as a normal one), kek wiped before the write
        void wipeCopies_(const std::size_t opened); // the other slot overwritten in base.prev and the tmp file, its blob files shredded
        void destroy_(void) noexcept; // both slots of every copy overwritten, then the files removed (the folder: the caller, after its lock)
        _nodiscard xnote::crypto::SecureBuffer readRegion_(void); // region _slot through EnvelopeReader, then N checked and the padding dropped (StorageBaseInvalid, StorageTooLarge)
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static xnote::storage::sealed::Header probe(const std::filesystem::path& folder); // clear part only (listing), never decrypts, never writes
        _cold void create(const xnote::storage::sealed::CreateSpec& spec, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress, const std::span<const std::uint8_t> image, const std::span<const std::uint8_t> other); // new file: the real slot at a random position, other = the empty base of the duress slot (ignored without duress); the base stays open (StorageBaseExists, StorageInvalidSpec, StorageIo)
        _cold _nodiscard xnote::storage::sealed::UnlockResult unlock(const xnote::crypto::SecureBuffer& passphrase, xnote::crypto::SecureBuffer& image); // counter written before the KDF; Opened fills image (real or duress alike), a wipe slot destroys the other one first; Destroyed: the files are gone (StorageBaseInvalid, StorageSchemaTooNew, StorageIo)
        _hot void save(const std::span<const std::uint8_t> image); // new envelope of the open region, the other one copied (StorageBaseClosed, StorageTooLarge, StorageIo)
        _cold void close(void) noexcept; // wipe the key, keep the file
        _cold _nodiscard xnote::crypto::SecureBuffer subKey(const std::string_view info) const; // hkdf(data key of the open region, {}, info), 32 bytes (blobs: ARCHITECTURE section 4 Blobs); StorageBaseClosed when the base is not unsealed
        _cold void setListing(const std::string& alias, const std::string& display_name, const int max_failures); // clear fields of the open base, written at the next save (StorageBaseClosed, StorageInvalidSpec)
        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline const std::filesystem::path& getFolder(void) const          {return this->_folder;};
        _cold _nodiscard inline const xnote::storage::sealed::Header& getHeader(void) const {return this->_header;};
        _cold _nodiscard inline bool isOpen(void) const     {return !this->_key.empty();};
        _cold _nodiscard inline bool hasPending(void) const {return this->_pending;};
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
