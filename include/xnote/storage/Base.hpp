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
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include "StorageType.hpp" // xnote::storage::BaseKind, xnote::storage::Mode
    #include <filesystem>      // std::filesystem::path
    #include <string>          // std::string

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
        #ifdef _WIN32
            void* _lock = nullptr; // HANDLE of <folder>/.lock (no write sharing)
        #else
            int _lock = -1; // fd of <folder>/.lock (flock)
        #endif

        // ---------- Pre-Function -------- //
        void lock_(void); // take <folder>/.lock (PID and a random token), StorageBaseLocked when held
        void unlock_(void) noexcept; // release and delete it
        void load_(void); // check the meta of the base, migrate it (backup in base.prev first)

    public:
        // ---------- Pre-Function -------- //
        _cold static void create(const std::filesystem::path& folder, const xnote::storage::Mode mode, const std::string& name); // new Open base (StorageBaseExists when one is there)
        _cold _nodiscard static bool isBase(const std::filesystem::path& folder); // a base file with a known magic
        _cold _nodiscard static std::string modeName(const xnote::storage::Mode mode); // notebook, profiler, vault
        _cold void open(const bool read_only = false); // lock the folder, open the file, run the migrations
        _cold void close(void) noexcept; // release the connection and the lock

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline const std::filesystem::path& getFolder(void) const {return this->_folder;};
        _cold _nodiscard inline xnote::storage::BaseKind getKind(void) const       {return this->_kind;};
        _cold _nodiscard inline xnote::storage::Mode getMode(void) const           {return this->_mode;};
        _cold _nodiscard inline const std::string& getName(void) const             {return this->_name;};
        _cold _nodiscard inline bool isOpen(void) const                            {return this->_db != nullptr;};
        _cold _nodiscard inline bool isReadOnly(void) const                        {return this->_readOnly;};
        _cold _nodiscard inline sqlite3* getHandle(void) const                     {return this->_db;};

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
