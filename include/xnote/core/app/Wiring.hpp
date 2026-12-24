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
##  @file Wiring.hpp

File Description:
##  Everything one run is made of, built once for the window, the terminal and the address: server, API, catalog, wizard, guard
\**************************************************************/

#ifndef WIRING_H
    #define WIRING_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                           // _cold, _nodiscard
    #include "../../api/routes/CompleteRoutes.hpp"       // xnote::api::CompleteRoutes
    #include "../../api/routes/ProfilerRoutes.hpp"       // xnote::api::ProfilerRoutes
    #include "../../api/routes/TransferRoutes.hpp"       // xnote::api::TransferRoutes
    #include "../../api/routes/NetworkRoutes.hpp"        // xnote::api::NetworkRoutes
    #include "../../api/routes/HistoryRoutes.hpp"        // xnote::api::HistoryRoutes
    #include "../../api/routes/TablesRoutes.hpp"         // xnote::api::TablesRoutes
    #include "../../api/routes/SearchRoutes.hpp"         // xnote::api::SearchRoutes
    #include "../../api/routes/RemoteRoutes.hpp"         // xnote::api::RemoteRoutes
    #include "../../install/wizard/Targets.hpp"          // xnote::install::Targets
    #include "../../api/routes/GraphRoutes.hpp"          // xnote::api::GraphRoutes
    #include "../../api/routes/VaultRoutes.hpp"          // xnote::api::VaultRoutes
    #include "../../install/wizard/Wizard.hpp"           // xnote::install::Wizard
    #include "../../api/routes/McpRoutes.hpp"            // xnote::api::McpRoutes
    #include "../../install/wizard/Roles.hpp"            // xnote::install::Roles
    #include "../../net/http/CurlClient.hpp"             // xnote::net::http::CurlClient
    #include "../../install/BaseCatalog.hpp"             // xnote::install::BaseCatalog
    #include "../../net/tor/TorService.hpp"              // xnote::net::tor::TorService
    #include "../../server/e2e/Remote.hpp"               // xnote::server::e2e::Remote
    #include "../../server/IAssets.hpp"                  // xnote::server::IAssets
    #include "../../server/Server.hpp"                   // xnote::server::Server
    #include "../base/BaseOpener.hpp"                    // xnote::core::BaseOpener
    #include "../../osint/Tools.hpp"                     // xnote::osint::ToolRunner
    #include "../../guard/Guard.hpp"                     // xnote::guard::Guard
    #include "../../api/ApiType.hpp"                     // xnote::api::SessionInfo
    #include "../base/OpenBase.hpp"                      // xnote::core::OpenBase
    #include "../../api/Api.hpp"                         // xnote::api::Api
    #include "../CoreType.hpp"                           // xnote::core::Options, Service
    #include <functional>                                // std::function
    #include <optional>                                  // std::optional
    #include <memory>                                    // std::unique_ptr
    #include <string>                                    // std::string

namespace xnote::core { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Declaration order is the reverse of the end: the guard stops first, then the base (its last changes still reach the server), the
// wizard and the catalog, the opener, the routes and the server. `stop` is called by the guard's wipe (the app ends)
class Wiring {
    private:
        const xnote::core::Options& _options;
        bool _sealedGiven = false; // the base of the command line is a sealed one

        // ---------- Pre-Function -------- //
        _cold void serveRemote_(void); // the server mode asked on the command line, after the start
        _cold _nodiscard xnote::guard::WipeSteps wipeSteps_(std::function<void(void)> stop); // what a wipe does, in the order of the guard
        _cold void openLaunchBase_(const xnote::core::Options& options); // the base of the command line or the demo
        _cold void serveWeb_(void); // the web UI, the guard's eye on the requests and the listener of the server mode
        _cold void installApi_(const xnote::core::Options& options); // the API on the base and the catalog

    public:
        const std::shared_ptr<xnote::server::IAssets> assets; // the web UI, given by the application
        xnote::server::Server server;
        std::unique_ptr<xnote::server::e2e::Remote> remote; // the listener of the server mode, off until asked; stopped by the destructor before the routes end
        xnote::api::Api api;
        xnote::core::BaseOpener opener;
        xnote::install::RoleFacts facts;
        xnote::install::AppRole role;
        xnote::install::BaseCatalog catalog;
        xnote::install::TargetsConfig targetsConfig;
        xnote::install::Targets targets;
        xnote::install::Wizard wizard;
        std::optional<xnote::core::OpenBase> base; // the base of the command line or the demo; none: the picker only
        xnote::api::SessionInfo session;
        std::unique_ptr<xnote::guard::Guard> guard;
        std::unique_ptr<xnote::api::TablesRoutes> tablesRoutes; // the query of the rows and the column routes
        std::unique_ptr<xnote::api::GraphRoutes> graphRoutes; // the shared graph
        std::unique_ptr<xnote::api::VaultRoutes> vaultRoutes; // secrets, audit and generator of the Vault
        std::unique_ptr<xnote::api::TransferRoutes> transferRoutes; // export, import and migration
        xnote::net::http::CurlClient httpClient; // every outgoing request
        std::unique_ptr<xnote::net::tor::TorService> tor; // started at the first request of a base on the Tor route
        std::unique_ptr<xnote::osint::ToolRunner> toolRunner; // the external OSINT tools
        std::unique_ptr<xnote::api::NetworkRoutes> networkRoutes; // after what it uses: it ends before
        std::unique_ptr<xnote::api::ProfilerRoutes> profilerRoutes; // go to, answers, sheet and text tool of the Profiler
        std::unique_ptr<xnote::api::McpRoutes> mcpRoutes; // the second listener, off until asked
        std::unique_ptr<xnote::api::RemoteRoutes> remoteRoutes; // server mode and paired devices
        std::unique_ptr<xnote::api::HistoryRoutes> historyRoutes; // history, revert, trash and the purge job
        std::unique_ptr<xnote::api::SearchRoutes> searchRoutes; // search, index status and the rebuild job
        std::unique_ptr<xnote::api::CompleteRoutes> completeRoutes; // completion, related, classify, palette recents, cross-base search

        // ---------- Pre-Function -------- //
        _cold _nodiscard bool windowSensitive(void); // the rule of core/Front.hpp on this install
        _cold void mount(const std::string& windowKind, const std::string& windowName); // the session says which front-end runs, then the routes and the guard are installed
        _cold _nodiscard xnote::core::Service service(void); // start / stop of the server and the guard, for App::loop
        _cold void finish(void); // after the loop: a signal while a sensitive base is open is a wipe, then the wizard job ends

        // ------------ Operator ---------- //
        Wiring& operator=(const Wiring& other) = delete;
        Wiring& operator=(Wiring&& other) = delete;

        // ---------- Constructor --------- //
        Wiring(const xnote::core::Options& options, std::shared_ptr<xnote::server::IAssets> pages, std::function<void(void)> stop); // pages: not null (InvalidArgument)
        Wiring(const Wiring& other) = delete;
        Wiring(Wiring&& other) = delete;

        // ----------- Destructor --------- //
        ~Wiring(); // the listener of the server mode first: it dispatches into the routes
};

} // namespace end

#endif /* WIRING_H */
