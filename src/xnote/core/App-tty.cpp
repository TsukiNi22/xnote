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
##  @file App-tty.cpp

File Description:
##  Run loop of the terminal UI (--tty): the local server and the guard beside it, the screens on the same services as the web UI
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/BaseCatalog.hpp"
#include "xnote/install/InstallType.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/core/BaseOpener.hpp"
#include "xnote/guard/GuardType.hpp"
#include "xnote/install/Levels.hpp"
#include "xnote/server/Server.hpp"
#include "xnote/core/OpenBase.hpp"
#include "xnote/tty/ITerminal.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/core/Signals.hpp"
#include "xnote/tty/Strings.hpp"
#include "xnote/tty/Painter.hpp"
#include "xnote/guard/Guard.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/core/Roots.hpp"
#include "xnote/tty/Editor.hpp"
#include "xnote/ui/Assets.hpp"
#include "xnote/core/App.hpp"
#include "xnote/tty/Tty.hpp"
#include "xnote/api/Api.hpp"
#include <optional>
#include <cstdlib>
#include <memory>

// The listing entry of an unlocked base as the API registry knows it
static xnote::api::BaseInfo info_of(const xnote::install::BaseEntry& entry)
{
    xnote::api::BaseInfo info;

    info.id = entry.id;
    info.alias = entry.alias;
    info.displayName = entry.displayName;
    info.mode = entry.mode;
    info.kind = entry.kind;
    info.level = entry.level;
    info.name = entry.name;
    info.owner = entry.owner;
    info.created = entry.created;
    info.locked = false;
    info.open = true;
    info.readOnly = entry.readOnly;
    return info;
}

// LANG / LC_ALL / LC_MESSAGES, the first one that names a language we have; English otherwise
static xnote::tty::Lang environment_lang(void)
{
    xnote::tty::Lang lang = xnote::tty::Lang::En;

    for (const char* name: {"LC_ALL", "LC_MESSAGES", "LANG"}) {
        const char* value = std::getenv(name);

        if (value != nullptr && value[0] != '\0' && xnote::tty::Strings::parse(value, lang)) break;
    }
    return lang;
}

void xnote::core::App::runTty_(void)
{
    // The terminal first: without one nothing is started
    std::unique_ptr<xnote::tty::ITerminal> terminal = xnote::tty::make_terminal();

    // Same wiring as the window run (runLocal_), the server and the guard included: the web UI can be opened beside the terminal with
    // the address of the settings screen. Declaration order is the reverse of the end
    xnote::ui::Assets assets;

    if (this->_options.webDir.has_value()) assets.setWebDir(*this->_options.webDir);
    xnote::server::Server server(xnote::server::ServerConfig{.host = "127.0.0.1", .port = this->_options.port});
    xnote::api::Api api;
    xnote::core::BaseOpener opener;
    xnote::install::BaseCatalog catalog(opener, xnote::core::install_roots(this->_options));
    std::optional<xnote::core::OpenBase> base;
    xnote::api::SessionInfo session;
    xnote::guard::WipeSteps steps;

    // The wipe: the same four steps. The terminal UI sees the wipe through Guard::wiped and erases its screen
    steps.announce = [&server]() {server.publish("wipe", "{}");};
    steps.revoke = [&server]() {server.revoke();};
    steps.close = [this]() {this->requestStop();};
    steps.zero = [&api]() {api.wipeAll();};
    steps.lock = [&api](const std::string& id) {api.lockBase(id);};
    xnote::guard::GuardConfig config;

    if (this->_options.heartbeatTtl.has_value()) config.heartbeatTtl = std::chrono::seconds(*this->_options.heartbeatTtl);
    bool sealedBase = false;

    if (this->_options.base.has_value()) {
        std::optional<xnote::storage::Peek> peek;

        try {
            peek = xnote::storage::Base::peek(*this->_options.base);
        } catch (const utils::exception::IException&) {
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

    server.setFallback([&assets](const xnote::server::Request& request) {return assets.serve(request);});
    guard.setOnSensitive([&assets]() {assets.setNoStore();});
    server.setObserver([&guard](const xnote::server::Request& request) {guard.observe(request);});
    session.version = XNOTE_VERSION;
    session.readOnly = base.has_value() && base->getInfo().readOnly;
    api.setSession(session);
    api.setPublisher([&server](const std::string_view type, const std::string_view json) {server.publish(type, json);});
    api.setCatalog(catalog);
    api.setObserver([&guard, &catalog](const std::string& id, const bool opened) {
        if (!opened) {
            guard.closed(id);
            return;
        }
        const xnote::install::BaseEntry entry = catalog.find(id);

        if (entry.level != XNOTE_LEVEL_OPEN) guard.opened(id, entry.folder, xnote::install::Levels::sensitive(entry.level));
    });
    if (base.has_value()) api.addBase(base->getInfo(), base->getStore());
    api.install(server.getRouter());
    guard.install(server.getRouter());

    // What the screens call. A base opened here is registered in the API (the web UI beside sees it) and watched by the guard
    xnote::tty::Services services;

    services.catalog = &catalog;
    if (base.has_value()) services.held.push_back({base->getInfo(), &base->getStore()});
    services.launchBase = session.launchBase;
    services.opened = [&api, &guard](const xnote::install::OpenedBase& opened) {
        if (opened.store != nullptr) api.addBase(info_of(opened.entry), *opened.store);
        if (opened.entry.level != XNOTE_LEVEL_OPEN) guard.opened(opened.entry.id, opened.entry.folder, xnote::install::Levels::sensitive(opened.entry.level));
    };
    services.lock = [&api](const std::string& id) {api.lockBase(id);};
    services.armed = [&guard]() {return guard.armed();};
    services.panic = [&guard]() {(void)guard.panic();};
    services.touch = [&guard]() {guard.touch();};
    services.beat = [&guard]() {guard.beat();}; // no page here: the loop of the UI is the heartbeat
    services.wiped = [&guard]() {return guard.wiped();};
    services.stopped = [this]() {return xnote::core::stop_signalled();};
    services.external = [](const std::string& text) {return xnote::tty::edit_external(text);};

    xnote::tty::Config look;

    look.lang = environment_lang();
    xnote::core::clear_stop_signal();
    xnote::core::install_stop_signals();
    try {
        server.start();
        guard.start();
        services.address = server.getLaunchUrl();
        xnote::tty::Tty tty(*terminal, services, look);

        tty.run();
    } catch (...) {
        guard.stop();
        server.stop();
        xnote::core::restore_stop_signals();
        throw;
    }
    guard.stop();
    server.stop();
    // A signal while a sensitive base is unlocked is a wipe, as in the window run
    if (xnote::core::stop_signalled() && guard.armed()) (void)guard.wipe(xnote::guard::Reason::Signal);
    xnote::core::restore_stop_signals();
}
