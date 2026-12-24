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
##  @file Wiring.cpp

File Description:
##  Everything one run is made of, built once for the window, the terminal and the address
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/server/e2e/Invite.hpp"
#include "xnote/core/app/Signals.hpp"
#include "xnote/core/app/Wiring.hpp"
#include "xnote/core/base/Roots.hpp"
#include "xnote/install/Levels.hpp"
#include "xnote/core/app/Front.hpp"
#include "xnote/tty/ITerminal.hpp"
#include "xnote/storage/Base.hpp"
#include <x/app/paths/Paths.hpp>
#include <filesystem>
#include <iostream>
#include <cstdlib>
#include <string>

/* ------------------------------- helpers ------------------------------- */

namespace {

std::string variable(const char* name)
{
    return std::getenv(name) != nullptr ? std::getenv(name) : "";
}

xnote::install::RoleFacts facts_of(const xnote::core::Options& options)
{
    xnote::install::RoleFacts facts;

    facts.serve = options.role == xnote::core::Role::Serve;
    facts.baseGiven = options.base.has_value();
    facts.demo = options.demo;
    facts.basesDir = options.basesDir;
    facts.program = xnote::core::program_folder();
    return facts;
}

xnote::install::TargetsConfig targets_of(const xnote::install::RoleFacts& facts)
{
    xnote::install::TargetsConfig config;
    const std::string home = !variable("HOME").empty() ? variable("HOME") : variable("USERPROFILE");
    const std::string user = !variable("USER").empty() ? variable("USER") : variable("USERNAME");

    config.program = facts.program;
    config.home = home;
    config.data = xnote::core::install_roots(xnote::core::Options{}, {}).front().parent_path();
    if (!user.empty()) config.mediaRoots = {std::filesystem::path("/run/media") / user, std::filesystem::path("/media") / user};
    return config;
}

} // namespace

/* ------------------------------- Wiring ------------------------------- */

xnote::guard::WipeSteps xnote::core::Wiring::wipeSteps_(std::function<void(void)> stop)
{
    xnote::guard::WipeSteps steps;

    // The wipe, in the order of the guard: the pages go blank, the sealed and sensitive bases are zeroed, the cookies die, the app ends
    steps.announce = [this]() {this->server.publish("wipe", "{}");};
    steps.revoke = [this]() {
        this->server.revoke();
        this->remote->revoke();
    };
    steps.close = std::move(stop);
    // zero: every unlocked sealed or sensitive base of the catalog, without a final save; lock: one of them, saved first (the idle lock)
    steps.zero = [this]() {
        if (this->mcpRoutes) this->mcpRoutes->stop(); // no AI call while the bases are zeroed
        this->api.wipeAll();
        if (this->completeRoutes) this->completeRoutes->clear(); // the palette recents of the wiped bases
    };
    steps.lock = [this](const std::string& id) {this->api.lockBase(id);};
    return steps;
}

void xnote::core::Wiring::openLaunchBase_(const xnote::core::Options& options)
{
    // The base of the command line. An encrypted one cannot be opened without its passphrase: it is listed with the others and
    // the picker selects it. An Open one is held from the start under its own id, so the catalog must not list it a second time
    if (options.base.has_value()) {
        std::optional<xnote::storage::Peek> peek;

        try {
            peek = xnote::storage::Base::peek(*options.base);
        } catch (const utils::exception::IException&) { // damaged: OpenBase below says why
            peek.reset();
        }
        if (peek.has_value() && peek->kind == xnote::storage::BaseKind::Sealed) {
            this->catalog.addFolder(*options.base);
            this->session.launchBase = this->catalog.idOf(*options.base);
            this->_sealedGiven = true;
        } else this->catalog.exclude(*options.base);
    }
    if ((options.base.has_value() && !this->_sealedGiven) || options.demo) this->base.emplace(options);
}

void xnote::core::Wiring::serveWeb_(void)
{
    // The web UI answers every GET that is not an API route (one handler, not one route per file)
    this->server.setFallback([this](const xnote::server::Request& request) {return this->assets->serve(request);});
    this->guard->setOnSensitive([this]() {this->assets->setNoStore();});
    this->server.setObserver([this](const xnote::server::Request& request) {this->guard->observe(request);});

    // The server mode: its own listener, the pairing and the tunnel; a tunnelled request is a request of this server
    this->remote = std::make_unique<xnote::server::e2e::Remote>(xnote::server::ServerConfig{}, [this](xnote::server::Request& request) {return this->server.handle(request);});
    this->remote->setAssets([this](const xnote::server::Request& request) {return this->assets->serve(request);}); // not observed: an unpaired device keeps nothing alive
    this->server.setMirror([this](const std::string_view type, const std::string_view json) {this->remote->publish(type, json);});
}

void xnote::core::Wiring::installApi_(const xnote::core::Options& options)
{
    // The API on the base: the writes of the Notebook kinds are validated, and each committed write is an event of the stream
    this->session.version = XNOTE_VERSION;
    this->session.readOnly = this->base.has_value() && this->base->getInfo().readOnly;
    this->session.appRole = std::string(xnote::install::Roles::name(this->role));
    this->api.setInstall({&this->wizard, &this->targets, this->role, xnote::core::install_roots(options).front(), xnote::install::Roles::portableFolder(this->facts).has_value()});
    this->api.setPublisher([this](const std::string_view type, const std::string_view json) {this->server.publish(type, json);});
    this->api.setCatalog(this->catalog);
    this->api.setObserver([this](const std::string& id, const bool opened) {
        if (!opened) {
            if (this->completeRoutes) this->completeRoutes->forget(id); // the palette recents live as long as the unlock
            this->guard->closed(id);
            return;
        }
        const xnote::install::BaseEntry entry = this->catalog.find(id);

        if (entry.level != XNOTE_LEVEL_OPEN) this->guard->opened(id, entry.folder, xnote::install::Levels::sensitive(entry.level)); // an Open base asks nothing of the guard
    });
    if (this->base.has_value()) {
        this->api.addBase(this->base->getInfo(), this->base->getStore());
        this->api.addBlobs(this->base->getInfo().id, this->base->getBlobs()); // the blob routes of the base of the command line and of the demo
    }
}

xnote::core::Wiring::Wiring(const xnote::core::Options& options, std::shared_ptr<xnote::server::IAssets> pages, std::function<void(void)> stop):
    _options(options),
    assets(std::move(pages)),
    server(xnote::server::ServerConfig{.host = "127.0.0.1", .port = options.port}),
    facts(facts_of(options)),
    role(xnote::install::Roles::detect(this->facts, this->opener)),
    catalog(this->opener, xnote::core::install_roots(options), this->role == xnote::install::AppRole::Main),
    targetsConfig(targets_of(this->facts)),
    targets(this->opener, this->targetsConfig),
    wizard(this->opener, this->targets) // after the opener (it ends first): a wizard job is joined by finish() before the end
{
    xnote::guard::GuardConfig config;

    // The web UI first (nothing else is opened for a folder without index.html): the embedded pack, or a folder for the development
    if (this->assets == nullptr) throw utils::exception::ErrorException(utils::exception::InternalCode::InvalidArgument, "no web UI given to the run");
    if (options.webDir.has_value()) this->assets->setWebDir(*options.webDir);

    xnote::guard::WipeSteps steps = this->wipeSteps_(std::move(stop));

    if (options.heartbeatTtl.has_value()) config.heartbeatTtl = std::chrono::seconds(*options.heartbeatTtl);

    this->openLaunchBase_(options);
    this->guard = std::make_unique<xnote::guard::Guard>(config, std::move(steps), xnote::guard::Sources{});

    this->serveWeb_();
    this->installApi_(options);
}

bool xnote::core::Wiring::windowSensitive(void)
{
    std::vector<xnote::install::BaseEntry> entries;

    try {
        entries = this->catalog.list();
    } catch (const utils::exception::IException&) { // not readable: the strict answer
        return this->role != xnote::install::AppRole::Main;
    }
    return xnote::core::window_sensitive(this->role, entries, this->_sealedGiven, this->base.has_value() && this->base->getInfo().level == XNOTE_LEVEL_OPEN);
}

void xnote::core::Wiring::mount(const std::string& windowKind, const std::string& windowName)
{
    this->session.windowKind = windowKind;
    this->session.windowName = windowName;
    this->api.setSession(this->session);
    this->api.install(this->server.getRouter());
    this->tablesRoutes = std::make_unique<xnote::api::TablesRoutes>(this->api);
    this->tablesRoutes->setPublisher([this](const std::string_view type, const std::string_view json) {this->server.publish(type, json);});
    this->tablesRoutes->install(this->server.getRouter());
    this->graphRoutes = std::make_unique<xnote::api::GraphRoutes>(this->api);
    this->graphRoutes->install(this->server.getRouter());
    this->vaultRoutes = std::make_unique<xnote::api::VaultRoutes>(this->api);
    this->vaultRoutes->install(this->server.getRouter());
    this->transferRoutes = std::make_unique<xnote::api::TransferRoutes>(this->api);
    this->transferRoutes->install(this->server.getRouter());
    // entry guards stay in the cache of the user: no data of a base is written there
    this->tor = std::make_unique<xnote::net::tor::TorService>(x::app::Paths("xnote").cache() / "tor");
    this->toolRunner = std::make_unique<xnote::osint::ToolRunner>(x::app::Paths("xnote").runtime() / "osint");
    this->networkRoutes = std::make_unique<xnote::api::NetworkRoutes>(this->api, this->httpClient, *this->tor, *this->toolRunner);
    this->networkRoutes->install(this->server.getRouter());
    this->profilerRoutes = std::make_unique<xnote::api::ProfilerRoutes>(this->api);
    this->profilerRoutes->install(this->server.getRouter());
    this->historyRoutes = std::make_unique<xnote::api::HistoryRoutes>(this->api);
    this->historyRoutes->setPublisher([this](const std::string_view type, const std::string_view json) {this->server.publish(type, json);});
    this->historyRoutes->setSweep([this](const std::string& id) {return this->api.sweepBlobs(id);}); // the purge's blob stage
    this->historyRoutes->install(this->server.getRouter());
    this->searchRoutes = std::make_unique<xnote::api::SearchRoutes>(this->api);
    this->searchRoutes->setPublisher([this](const std::string_view type, const std::string_view json) {this->server.publish(type, json);});
    this->searchRoutes->install(this->server.getRouter());
    this->completeRoutes = std::make_unique<xnote::api::CompleteRoutes>(this->api);
    this->completeRoutes->install(this->server.getRouter());
    this->mcpRoutes = std::make_unique<xnote::api::McpRoutes>(this->api);
    this->mcpRoutes->setPublisher([this](const std::string_view type, const std::string_view json) {this->server.publish(type, json);});
    this->mcpRoutes->install(this->server.getRouter());
    this->remoteRoutes = std::make_unique<xnote::api::RemoteRoutes>(*this->remote);
    this->remoteRoutes->install(this->server.getRouter());
    this->guard->install(this->server.getRouter());
}

xnote::core::Service xnote::core::Wiring::service(void)
{
    return {
        [this]() {
            this->server.start();
            this->guard->start();
            if (!this->_options.reach.empty()) this->serveRemote_();
        },
        [this]() {return this->server.getLaunchUrl();},
        [this]() {
            this->guard->stop();
            this->remote->stop();
            this->server.stop();
        },
    };
}

// xnote serve --lan, --tailscale or --bind: the code is shown here, at the start and each time it changes
void xnote::core::Wiring::serveRemote_(void)
{
    xnote::server::e2e::Remote* listener = this->remote.get();

    listener->getPairing().setAnnounce([listener](const std::string_view code) {
        std::cout << xnote::server::e2e::invite_text(listener->getUrl(), code, xnote::tty::is_terminal()) << std::flush;
    });
    // before it listens: what server mode does not protect (audit/SECURITY.md)
    std::cout << "server mode: the page travels over plain HTTP, an active attacker on the network can read the pairing code "
        "(use --tailscale on a network you do not trust); the cryptography of the page is not constant time; "
        "another device of the network can keep a pairing from succeeding; a paired device acts as you on the unlocked bases "
        "(it runs tools here or lowers the network route only if you allow it in Settings > Server)" << std::endl;
    this->remoteRoutes->enable(this->_options.reach, this->_options.bind, this->_options.port);
}

xnote::core::Wiring::~Wiring()
{
    if (this->remote) this->remote->stop();
}

void xnote::core::Wiring::finish(void)
{
    // A signal while a sensitive base is unlocked is a wipe (no final save), before the bases are closed by their destructors
    if (xnote::core::stop_signalled() && this->guard->armed()) (void)this->guard->wipe(xnote::guard::Reason::Signal);
    if (this->historyRoutes) this->historyRoutes->end(); // a purge job uses the bases: it ends before them
    if (this->searchRoutes) this->searchRoutes->end(); // so does a rebuild job
    this->api.endJobs(); // a wizard job still running uses the opener and the catalog: it ends before them
}
