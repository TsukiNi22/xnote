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
#include "xnote/server/ServerType.hpp"
#include "xnote/guard/GuardType.hpp"
#include "xnote/window/IWindow.hpp"
#include "xnote/server/Server.hpp"
#include "xnote/window/Window.hpp"
#include "xnote/core/OpenBase.hpp"
#include "xnote/core/Signals.hpp"
#include "xnote/guard/Guard.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/ui/Assets.hpp"
#include "xnote/core/App.hpp"
#include "xnote/api/Api.hpp"
#include <condition_variable>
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
    xnote::core::OpenBase base(this->_options);
    std::unique_ptr<xnote::window::IWindow> backend;
    xnote::api::SessionInfo session;
    xnote::guard::WipeSteps steps;

    // The wipe, in the order of the guard: the pages go blank, the sealed and sensitive bases are zeroed, the cookies die, the app ends
    steps.announce = [&server]() {server.publish("wipe", "{}");};
    steps.revoke = [&server]() {server.revoke();};
    steps.close = [this]() {this->requestStop();};
    // zero and lock: the unlocked sealed bases of the catalog (task 2.C) once it is wired here; the M1 base is an Open one

    xnote::guard::Guard guard(xnote::guard::GuardConfig{}, std::move(steps), {});

    // The web UI answers every GET that is not an API route (one handler, not one route per file)
    server.setFallback([&assets](const xnote::server::Request& request) {return assets.serve(request);});
    guard.setOnSensitive([&assets]() {assets.setNoStore();});
    server.setObserver([&guard](const xnote::server::Request& request) {guard.observe(request);});

    // The API on the base: the writes of the Notebook kinds are validated, and each committed write is an event of the stream
    session.version = XNOTE_VERSION;
    session.readOnly = base.getInfo().readOnly;
    api.setSession(session);
    api.setPublisher([&server](const std::string_view type, const std::string_view json) {server.publish(type, json);});
    api.addBase(base.getInfo(), base.getStore());
    api.install(server.getRouter());
    guard.install(server.getRouter());
    if (window) backend = xnote::window::make_window();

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
}
