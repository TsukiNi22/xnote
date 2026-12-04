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
#include "xnote/window/IWindow.hpp"
#include "xnote/server/Server.hpp"
#include "xnote/window/Window.hpp"
#include "xnote/core/Signals.hpp"
#include "xnote/ui/Assets.hpp"
#include "xnote/core/App.hpp"
#include <condition_variable>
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
    xnote::ui::Assets assets;
    xnote::server::Server server(xnote::server::ServerConfig{.host = "127.0.0.1", .port = this->_options.port});
    std::unique_ptr<xnote::window::IWindow> backend;

    // The web UI first (the routes are fixed once the server runs): the embedded pack, or a folder for the development
    if (this->_options.webDir.has_value()) assets.setWebDir(*this->_options.webDir);
    assets.mount(server.getRouter());
    if (window) backend = xnote::window::make_window();

    const xnote::core::Service service = {
        [&server]() {server.start();},
        [&server]() {return server.getLaunchUrl();},
        [&server]() {server.stop();},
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
    xnote::core::restore_stop_signals();
}
