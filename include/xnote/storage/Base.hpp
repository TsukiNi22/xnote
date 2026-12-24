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
##  @file Base.hpp

File Description:
##  Base folder: creation, kind, lock and SQLite connection
\**************************************************************/

#ifndef BASE_H
    #define BASE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>            // _cold, _hot, _nodiscard
    #include "../crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include "sealed/SealedFile.hpp"      // xnote::storage::sealed::SealedFile
    #include "sealed/SealedType.hpp"      // xnote::storage::sealed::CreateSpec, xnote::storage::sealed::UnlockResult
    #include "StorageType.hpp"            // xnote::storage::BaseKind, xnote::storage::Mode
    #include <string_view>                // std::string_view
    #include <filesystem>                 // std::filesystem::path
    #include <optional>                   // std::optional
    #include <cstdint>                    // std::int64_t, std::intptr_t
    #include <memory>                     // std::unique_ptr
    #include <string>                     // std::string

//----------------------------------------------------------------//
/* STRUCT */

struct sqlite3;

namespace xnote::storage { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// One base folder: <folder>/base.xnote (+ blobs/, base.prev, .lock), used by one thread at a time (its BaseWorker)
class Base {
    private:
        std::filesystem::path _folder;
        xnote::storage::BaseKind _kind = xnote::storage::BaseKind::Open;
        sqlite3* _db = nullptr; // nullptr = closed
        bool _readOnly = false;
        xnote::storage::Mode _mode = xnote::storage::Mode::Notebook; // read from the base at open
        std::string _name; // real name, read from the base at open
        std::string _owner; // owner, read from the base at open (empty = none)
        std::string _created; // creation time in unix ms as text, read from the base at open (empty = none)
        int _level = 0; // encrypted (1) + sensitive (2), read from the meta at open (0 when missing: M1 bases)
        std::unique_ptr<xnote::storage::sealed::SealedFile> _sealed; // the file of a sealed base, its key while unsealed
        std::int64_t _saved = 0; // total changes of the connection at the last save (sealed)
        std::intptr_t _lock = -1; // <folder>/.lock: its fd (flock), on Windows its HANDLE (no write sharing)

        // ---------- Pre-Function -------- //
        _cold _nodiscard static std::string lockText_(void); // what the lock file holds: PID and a random token
        void lock_(void); // take <folder>/.lock (storage/platform/<os>/BaseLock.cpp), StorageBaseLocked when held
        void unlock_(void) noexcept; // release and delete it
        _nodiscard bool load_(void); // check the meta of the base, migrate it (backup in base.prev first); true when it migrated

    public:
        // ---------- Pre-Function -------- //
        _cold static void create(const std::filesystem::path& folder, const xnote::storage::Mode mode, const std::string& name, const int level = 0, const std::string& owner = ""); // new Open base, level 0 or 2 and the owner kept in its meta (StorageBaseExists when one is there)
        _cold _nodiscard static bool isBase(const std::filesystem::path& folder); // a base file with a known magic
        _cold _nodiscard static std::optional<xnote::storage::Peek> peek(const std::filesystem::path& folder); // what the folder says without a lock: sealed = the clear header, Open = its meta through a read-only connection; nullopt = not a base (StorageBaseInvalid, StorageSchemaTooNew, StorageIo)
        _cold _nodiscard static std::string modeName(const xnote::storage::Mode mode); // notebook, profiler, vault
        _cold void open(const bool read_only = false); // lock the folder, open the file, run the migrations
        _cold void close(void) noexcept; // release the connection and the lock (a sealed base: no save, the key wiped)
        /* sealed base */
        _cold void createSealed(const xnote::storage::sealed::CreateSpec& spec, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress); // lock the folder, write a new sealed base (duress: its empty base or nothing), leave it open (StorageBaseExists, StorageInvalidSpec, StorageIo)
        _cold _nodiscard xnote::storage::sealed::UnlockResult unseal(const xnote::crypto::SecureBuffer& passphrase, const bool read_only = false); // lock the folder, counter, KDF, slots; Opened: the image in memory, migrated; else the folder released (StorageNotSealed, StorageBaseLocked, StorageBaseInvalid, StorageIo)
        _cold _nodiscard xnote::crypto::SecureBuffer subKey(const std::string_view info) const; // hkdf of the data key of the open region (the blobs keys); StorageNotSealed on an Open base, StorageBaseClosed when not open
        _hot void save(void); // a sealed base whose connection changed since the last save: atomic save; else nothing (StorageIo)
        _hot _nodiscard bool isDirty(void) const; // a sealed base changed since its last save
        _cold void setListing(const std::string& alias, const std::string& display_name, const int max_failures); // clear fields of an unsealed base, written at the next save (StorageNotSealed, StorageReadOnly, StorageInvalidSpec)

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline const std::filesystem::path& getFolder(void) const              {return this->_folder;};
        _cold _nodiscard inline xnote::storage::BaseKind getKind(void) const                    {return this->_kind;};
        _cold _nodiscard inline xnote::storage::Mode getMode(void) const                        {return this->_mode;};
        _cold _nodiscard inline const std::string& getName(void) const                          {return this->_name;};
        _cold _nodiscard inline const std::string& getOwner(void) const                         {return this->_owner;};
        _cold _nodiscard inline const std::string& getCreated(void) const                       {return this->_created;};
        _cold _nodiscard inline int getLevel(void) const                                        {return this->_level;};
        _cold _nodiscard inline bool isOpen(void) const                                         {return this->_db != nullptr;};
        _cold _nodiscard inline bool isReadOnly(void) const                                     {return this->_readOnly;};
        _cold _nodiscard inline sqlite3* getHandle(void) const                                  {return this->_db;};
        _cold _nodiscard inline const xnote::storage::sealed::SealedFile* getSealed(void) const {return this->_sealed.get();}; // header of an unsealed base (clear fields as set), nullptr otherwise

        /* panic */
        _cold inline void wipe(void) noexcept {this->close();}; // close at once without a save (a sealed base: the key and the image wiped)

        // ------------ Operator ---------- //
        Base& operator=(const Base& other) = delete;
        Base& operator=(Base&& other) = delete;

        // ---------- Constructor --------- //
        Base(const std::filesystem::path& folder): _folder{folder} { /* Nothing */ }; // nothing opened yet

        Base(const Base& other) = delete;
        Base(Base&& other) = delete;

        // ----------- Destructor --------- //
        ~Base() noexcept; // close
};

} // namespace end
#endif /* BASE_H */
