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
##  @file Api.hpp

File Description:
##  JSON API: registry of the open bases and the routes under /api/v1 (session, bases, generic record routes)
\**************************************************************/

#ifndef API_H
    #define API_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _hot, _nodiscard
    #include "../install/wizard/Wizard.hpp"  // xnote::install::Wizard, WizardResult
    #include "../install/wizard/Roles.hpp"   // xnote::install::AppRole
    #include "../install/BaseCatalog.hpp"    // xnote::install::BaseCatalog, BaseEntry
    #include "../server/ServerType.hpp"      // xnote::server::Request, Response, Handler
    #include "../server/Router.hpp"          // xnote::server::Router
    #include "IRecordStore.hpp"              // xnote::api::IRecordStore
    #include "routes/Blobs.hpp"              // xnote::api::Blobs
    #include "ApiType.hpp"                   // xnote::api::BaseInfo, SessionInfo
    #include <shared_mutex>                  // std::shared_mutex
    #include <string_view>                   // std::string_view
    #include <filesystem>                    // std::filesystem::path
    #include <functional>                    // std::function
    #include <thread>                        // std::jthread
    #include <memory>                        // std::shared_ptr
    #include <vector>                        // std::vector
    #include <string>                        // std::string
    #include <mutex>                         // std::mutex
    #include <map>                           // std::map

namespace xnote::api { // namespace start
//----------------------------------------------------------------//
/* TYPEDEF */

// Sends an event of the SSE stream: type (change, job, lock, wipe), data (JSON text)
using Publisher = std::function<void(const std::string_view type, const std::string_view json)>;

// A base of the catalog was unlocked, created or opened (true), or locked (false): the guard watches it from then on, or no more
using BaseObserver = std::function<void(const std::string& id, const bool opened)>;

//----------------------------------------------------------------//
/* STRUCT */

// What the install routes need (set by the core; none: these routes answer 404)
struct InstallContext {
    xnote::install::Wizard* wizard = nullptr;
    const xnote::install::Targets* targets = nullptr;
    xnote::install::AppRole role = xnote::install::AppRole::Launcher;
    std::filesystem::path folder; // the install folder of the process
    bool portable = false;        // explicit or next to the binary
};

//----------------------------------------------------------------//
/* CLASS */

// Routes of ARCHITECTURE section 6; the stores stay owned by the caller (remove a base only once the server is stopped)
class Api {
    public: // xstyle: ignore CPP-ACCESS-ORDER (nested types the members and the callers both name)
        struct Job; // a wizard run: its state, its result, its thread (defined in Install.cpp)
        struct Listed { // a base as GET /bases lists it
            xnote::api::BaseInfo info;
            xnote::api::IRecordStore* store = nullptr; // an unlocked base, else nullptr
        };

    private:
        struct Alive { // shared with the change listeners: the Api ends only once no listener runs
            std::shared_mutex lock;
            bool alive = true; // false: the Api is gone, a listener returns at once
        };
        struct Entry {
            xnote::api::BaseInfo info;
            xnote::api::IRecordStore* store = nullptr;
            xnote::storage::blobs::BlobService* blobs = nullptr; // M4: the blob routes of this base (none: 404)
        };

        xnote::api::SessionInfo _session;
        xnote::api::Publisher _publisher;
        xnote::api::BaseObserver _observer;
        xnote::install::BaseCatalog* _catalog = nullptr; // discovery, create, unlock, lock (none: only the bases added by addBase)
        mutable std::map<std::string, xnote::api::Api::Entry> _bases; // by id; changed by the unlock and lock routes
        mutable std::shared_mutex _lock;
        std::shared_ptr<xnote::api::Api::Alive> _alive = std::make_shared<xnote::api::Api::Alive>();
        xnote::api::InstallContext _install;
        std::unique_ptr<xnote::api::Blobs> _blobs; // handlers of the blob routes, built by install()
        mutable std::mutex _jobLock;
        mutable std::shared_ptr<xnote::api::Api::Job> _job; // the last one; declared last: it ends (joins its thread) before the members above

        // ---------- Pre-Function -------- //
        /* tools */
        _hot _nodiscard xnote::api::Api::Entry resolve_(const xnote::server::Request& request, const bool write) const; // ApiBaseNotFound, ApiBaseLocked, StorageReadOnly
        _cold void register_(const xnote::api::BaseInfo& info, xnote::api::IRecordStore& store, xnote::storage::blobs::BlobService* blobs = nullptr) const; // the entry of a base that is now unlocked
        _cold void publish_(const std::string_view type, const std::string_view json) const;
        _cold void notify_(const std::string& id, const bool opened) const; // the observer, outside the registry lock; its exception is lost
        _hot _nodiscard xnote::server::Handler guard_(xnote::server::Response (xnote::api::Api::*route)(const xnote::server::Request&) const); // route + the answer of its exceptions

        _cold void mainOnly_(void) const; // InstallRoleRefused outside the main app role, ServerNotFound without install context
        _cold void publishJob_(const xnote::api::Api::Job& job) const; // event job
        _hot void flush_(const std::string& id, const bool only_after_failure) const; // waits for the file of the base {id} (BaseWorker::flush, 20 s at most); nothing without a worker; StorageIo and the errors of the save
        _hot _nodiscard xnote::server::Response durable_(const xnote::server::Request& request, const xnote::server::Handler& handler) const; // a write under /b/{b}/ is answered once it is on disk, and refused while the last save failed

        /* routes */
        _cold _nodiscard xnote::server::Response getInstall_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response getTargets_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response checkInstall_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response runInstall_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response getJob_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response launchJob_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response scanBases_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response getSettings_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response putSettings_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response getSession_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response getBases_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response createBase_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response unlockBase_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response openBase_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response lockBase_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response listRecords_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response createRecord_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response getRecord_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response replaceRecord_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response patchRecord_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response deleteRecord_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response getCalendar_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response getTasks_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response getJournal_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response useTemplate_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response getBacklinks_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response getContent_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response putContent_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Handler blob_(xnote::server::Response (xnote::api::Blobs::*route)(const xnote::server::Request&) const) const; // a blob route: the handlers of Blobs over the service of {b}

    public:
        // ---------- Pre-Function -------- //
        _cold void install(xnote::server::Router& router); // adds the routes; the api must outlive the router
        _cold void addBlobs(const std::string& id, xnote::storage::blobs::BlobService& blobs); // the blob routes of a base added by addBase (tests, demo); the opener gives its own with the base
        _cold void removeBase(const std::string& id);
        _cold _nodiscard std::uint64_t sweepBlobs(const std::string& id) const; // the blob sweep of an unlocked base (rows removed; 0 without blobs), the registry held shared so a lock waits for it
        _cold _nodiscard std::vector<xnote::api::Api::Listed> listed(void) const; // every base in the order of GET /bases, with the store of the unlocked ones (a snapshot: a lock may come after it)
        _cold _nodiscard xnote::storage::blobs::BlobService* blobsOf(const std::string& id) const; // the blob service of an unlocked base, else nullptr
        _cold _nodiscard bool find(const std::string& id, xnote::api::BaseInfo& info, xnote::api::IRecordStore*& store) const; // an unlocked base of the registry (the terminal UI joins one the web UI unlocked); false when it is not there
        _cold void endJobs(void); // joins the wizard job when one is running (the core calls it before the opener ends)
        _cold void setPublisher(xnote::api::Publisher publisher); // call before addBase
        _cold void setObserver(xnote::api::BaseObserver observer); // call before install: the bases of the catalog that open (create, unlock, open) and lock; not the ones of addBase
        _cold void lockBase(const std::string& id) const; // what POST /bases/{b}/lock does (idle lock of the guard): registry, opener, event `lock`; the opener's exception comes last
        _cold void wipeAll(void) const; // panic: every sealed or sensitive base zeroed (no final save) and locked, no event (the guard publishes `wipe` first); never throws

        // ------------ Function ---------- //
        /* setter */
        _cold _nodiscard inline const std::filesystem::path& installFolder(void) const               {return this->_install.folder;}; // empty without install context
        _cold inline void setInstall(const xnote::api::InstallContext& install)                      {this->_install = install;}; // before install
        _cold inline void setSession(const xnote::api::SessionInfo& session)                         {this->_session = session;}; // before install
        _cold inline void setCatalog(xnote::install::BaseCatalog& catalog)                           {this->_catalog = &catalog;}; // before install: /bases lists its bases, unlock and lock go through it
        _cold inline void addBase(const xnote::api::BaseInfo& info, xnote::api::IRecordStore& store) {this->register_(info, store);}; // its changes go to the publisher; replaces a base with the same id

        // ------------ Operator ---------- //
        Api& operator=(const Api& other) = delete;
        Api& operator=(Api&& other) = delete;

        // ---------- Constructor --------- //
        Api() = default;

        Api(const Api& other) = delete;
        Api(Api&& other) = delete;

        // ----------- Destructor --------- //
        ~Api(); // ends the wizard job first
};

} // namespace end
#endif /* API_H */
