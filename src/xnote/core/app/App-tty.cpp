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
#include "xnote/core/base/BaseOpener.hpp"
#include "xnote/install/BaseCatalog.hpp"
#include "xnote/install/InstallType.hpp"
#include "xnote/core/base/OpenBase.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/tty/editor/Editor.hpp"
#include "xnote/core/app/Signals.hpp"
#include "xnote/tty/term/Painter.hpp"
#include "xnote/guard/GuardType.hpp"
#include "xnote/core/base/Roots.hpp"
#include "xnote/core/app/Wiring.hpp"
#include "xnote/install/Levels.hpp"
#include "xnote/server/Server.hpp"
#include "xnote/tty/ITerminal.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/core/app/App.hpp"
#include "xnote/tty/Strings.hpp"
#include "xnote/guard/Guard.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/ui/Assets.hpp"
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

void xnote::core::App::runTerminal_(xnote::core::Wiring& wiring, xnote::tty::ITerminal& terminal, const std::function<void(void)>& started)
{
    xnote::guard::Guard& guard = *wiring.guard;
    xnote::api::Api& api = wiring.api;

    // What the screens call. A base opened here is registered in the API (the web UI beside sees it) and watched by the guard
    xnote::tty::Services services;

    services.catalog = &wiring.catalog;
    services.wizard = &wiring.wizard;
    services.targets = &wiring.targets;
    services.mainRole = wiring.role == xnote::install::AppRole::Main;
    services.shared = [&api](const std::string& id) -> std::optional<xnote::tty::Held> { // a base the web UI unlocked: one open base for both front-ends
        xnote::tty::Held held;

        if (!api.find(id, held.info, held.store)) return std::nullopt;
        return held;
    };
    if (wiring.base.has_value()) services.held.push_back({wiring.base->getInfo(), &wiring.base->getStore()});
    services.launchBase = wiring.session.launchBase;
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
    try {
        wiring.server.start();
        guard.start();
        if (started) started();
        services.address = wiring.server.getLaunchUrl();
        xnote::tty::Tty tty(terminal, services, look);

        tty.run();
    } catch (...) {
        guard.stop();
        wiring.server.stop();
        throw;
    }
    guard.stop();
    wiring.server.stop();
}
