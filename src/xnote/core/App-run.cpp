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
##  @file App-run.cpp

File Description:
##  Run loop of the app: the local server, the window or the browser on it, the stop
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/BaseCatalog.hpp"
#include "xnote/install/InstallType.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/core/BaseOpener.hpp"
#include "xnote/guard/GuardType.hpp"
#include "xnote/install/wizard/Wizard.hpp"
#include "xnote/install/wizard/Targets.hpp"
#include "xnote/install/wizard/Roles.hpp"
#include "xnote/install/Levels.hpp"
#include "xnote/window/IWindow.hpp"
#include "xnote/server/Server.hpp"
#include "xnote/window/Window.hpp"
#include "xnote/core/OpenBase.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/core/Signals.hpp"
#include "xnote/core/Roots.hpp"
#include "xnote/guard/Guard.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/ui/Assets.hpp"
#include "xnote/core/App.hpp"
#include "xnote/api/Api.hpp"
#include <condition_variable>
#include <cstdlib>
#include <string>
#include <optional>
#include <string_view>
#include <stop_token>
#include <iostream>
#include <chrono>
#include <thread>
#include <memory>
#include <mutex>

// A signal sets a flag only: the loop looks at it at this rhythm (a wake-up costs nothing, there is no work between two)
static constexpr std::chrono::milliseconds SIGNAL_POLL = std::chrono::milliseconds(200);

void xnote::core::App::requestStop(void) noexcept
{
    {
        std::lock_guard<std::mutex> lock(this->_mutex);
        this->_stop = true;
    }
    this->_cv.notify_all();
}

bool xnote::core::App::waitStop_(const std::stop_token token)
{
    std::unique_lock<std::mutex> lock(this->_mutex);

    while (!this->_stop) {
        if (xnote::core::stop_signalled()) this->_stop = true;
        else if (token.stop_requested()) return false;
        else this->_cv.wait_for(lock, token, SIGNAL_POLL, [this]() {return this->_stop;});
    }
    return true;
}

void xnote::core::App::loop(const xnote::core::Service& service, xnote::window::IWindow* window, std::ostream& out)
{
    service.start();
    try {
        const std::string url = service.launchUrl();

        // No window: the address is the output (a script, a remote shell, another browser)
        if (window == nullptr) out << url << std::endl;
        else {
            try {
                window->open(url);
            } catch (const utils::exception::IException& e) { // the run goes on: the page is opened by hand
                out << "The " << window->name() << " could not be opened (" << e.what() << "). Open this address by hand:\n" << url << std::endl;
            }
        }

        if (window != nullptr && window->tracksClose()) {
            // The window ends the run when the user closes it; a stop request closes the window
            std::jthread watcher([this, window](std::stop_token token) {if (this->waitStop_(token)) window->close();});
            window->wait();
            this->requestStop();
        } else
            (void)this->waitStop_();
    } catch (...) {
        service.stop();
        throw;
    }
    service.stop();
}

void xnote::core::App::runLocal_(const bool window)
{
    // Declaration order is the reverse of the end: the base stops first (its last changes still reach the server), then the routes, then the server
    xnote::ui::Assets assets;

    // The web UI first (nothing else is opened for a folder without index.html): the embedded pack, or a folder for the development
    if (this->_options.webDir.has_value()) assets.setWebDir(*this->_options.webDir);

    xnote::server::Server server(xnote::server::ServerConfig{.host = "127.0.0.1", .port = this->_options.port});
    xnote::api::Api api;
    xnote::core::BaseOpener opener; // the bases unlocked here stop with it, after the catalog and before the routes and the server
    xnote::install::RoleFacts facts; // the role of the launch (ARCHITECTURE section 6, "Install, roles and settings"): the main app opens Open bases only and runs the wizard
    const std::string home = std::getenv("HOME") != nullptr ? std::getenv("HOME") : (std::getenv("USERPROFILE") != nullptr ? std::getenv("USERPROFILE") : "");
    const std::string user = std::getenv("USER") != nullptr ? std::getenv("USER") : (std::getenv("USERNAME") != nullptr ? std::getenv("USERNAME") : "");

    facts.serve = this->_options.role == xnote::core::Role::Serve;
    facts.baseGiven = this->_options.base.has_value();
    facts.demo = this->_options.demo;
    facts.basesDir = this->_options.basesDir;
    facts.program = xnote::core::program_folder();
    const xnote::install::AppRole appRole = xnote::install::Roles::detect(facts, opener);
    xnote::install::BaseCatalog catalog(opener, xnote::core::install_roots(this->_options), appRole == xnote::install::AppRole::Main);
    xnote::install::TargetsConfig targetsConfig;

    targetsConfig.program = facts.program;
    targetsConfig.home = home;
    targetsConfig.data = xnote::core::install_roots(xnote::core::Options{}, {}).front().parent_path();
    if (!user.empty()) targetsConfig.mediaRoots = {std::filesystem::path("/run/media") / user, std::filesystem::path("/media") / user};
    xnote::install::Targets targets(opener, targetsConfig);
    xnote::install::Wizard wizard(opener, targets); // after the opener (it ends first): a wizard job is joined by api.endJobs() before the end
    std::optional<xnote::core::OpenBase> base; // the base of the command line or the demo; none: the picker only
    std::unique_ptr<xnote::window::IWindow> backend;
    xnote::api::SessionInfo session;
    xnote::guard::WipeSteps steps;

    // The wipe, in the order of the guard: the pages go blank, the sealed and sensitive bases are zeroed, the cookies die, the app ends
    steps.announce = [&server]() {server.publish("wipe", "{}");};
    steps.revoke = [&server]() {server.revoke();};
    steps.close = [this]() {this->requestStop();};
    // zero: every unlocked sealed or sensitive base of the catalog, without a final save; lock: one of them, saved first (the idle lock)
    steps.zero = [&api]() {api.wipeAll();};
    steps.lock = [&api](const std::string& id) {api.lockBase(id);};

    xnote::guard::GuardConfig config;

    if (this->_options.heartbeatTtl.has_value()) config.heartbeatTtl = std::chrono::seconds(*this->_options.heartbeatTtl);

    // The base of the command line. An encrypted one cannot be opened without its passphrase: it is listed with the others and
    // the picker selects it. An Open one is held from the start under its own id, so the catalog must not list it a second time
    bool sealedBase = false;

    if (this->_options.base.has_value()) {
        std::optional<xnote::storage::Peek> peek;

        try {
            peek = xnote::storage::Base::peek(*this->_options.base);
        } catch (const utils::exception::IException&) { // damaged: OpenBase below says why
            peek.reset();
        }
        if (peek.has_value() && peek->kind == xnote::storage::BaseKind::Sealed) {
            catalog.addFolder(*this->_options.base);
            session.launchBase = catalog.idOf(*this->_options.base);
            sealedBase = true;
        } else catalog.exclude(*this->_options.base);
    }
    if ((this->_options.base.has_value() && !sealedBase) || this->_options.demo) base.emplace(this->_options);
    xnote::guard::Guard guard(config, std::move(steps), {});

    // The web UI answers every GET that is not an API route (one handler, not one route per file)
    server.setFallback([&assets](const xnote::server::Request& request) {return assets.serve(request);});
    guard.setOnSensitive([&assets]() {assets.setNoStore();});
    server.setObserver([&guard](const xnote::server::Request& request) {guard.observe(request);});

    // The API on the base: the writes of the Notebook kinds are validated, and each committed write is an event of the stream
    session.version = XNOTE_VERSION;
    session.readOnly = base.has_value() && base->getInfo().readOnly;
    session.appRole = std::string(xnote::install::Roles::name(appRole));
    api.setSession(session);
    api.setInstall({&wizard, &targets, appRole, xnote::core::install_roots(this->_options).front(), xnote::install::Roles::portableFolder(facts).has_value()});
    api.setPublisher([&server](const std::string_view type, const std::string_view json) {server.publish(type, json);});
    api.setCatalog(catalog);
    api.setObserver([&guard, &catalog](const std::string& id, const bool opened) {
        if (!opened) {
            guard.closed(id);
            return;
        }
        const xnote::install::BaseEntry entry = catalog.find(id);

        if (entry.level != XNOTE_LEVEL_OPEN) guard.opened(id, entry.folder, xnote::install::Levels::sensitive(entry.level)); // an Open base asks nothing of the guard
    });
    if (base.has_value()) api.addBase(base->getInfo(), base->getStore());
    api.install(server.getRouter());
    guard.install(server.getRouter());
    // The window of the chain; a sensitive base is or may be opened (the picker lists sealed bases) unless a plain base or the demo is the only one given.
    // No usable backend (nullptr): the address is printed, as with --no-window
    if (window) {
        xnote::window::WindowOptions windowOptions;

        windowOptions.sensitive = sealedBase || !(base.has_value() && base->getInfo().level == XNOTE_LEVEL_OPEN);
        backend = xnote::window::make_window(xnote::window::parse_choice(this->_options.windowChoice), windowOptions);
    }

    const xnote::core::Service service = {
        [&server, &guard]() {server.start(); guard.start();},
        [&server]() {return server.getLaunchUrl();},
        [&server, &guard]() {guard.stop(); server.stop();},
    };

    // Ctrl+C or a termination signal ends the loop; the handlers are removed at the end (a second Ctrl+C kills at once)
    xnote::core::clear_stop_signal();
    xnote::core::install_stop_signals();
    try {
        this->loop(service, backend.get(), std::cout);
    } catch (...) {
        xnote::core::restore_stop_signals();
        throw;
    }
    // A signal while a sensitive base is unlocked is a wipe (no final save), before the bases are closed by their destructors
    if (xnote::core::stop_signalled() && guard.armed()) (void)guard.wipe(xnote::guard::Reason::Signal);
    xnote::core::restore_stop_signals();
    api.endJobs(); // a wizard job still running uses the opener and the catalog: it ends before them
}
