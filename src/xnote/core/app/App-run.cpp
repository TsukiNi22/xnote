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
#include "xnote/install/wizard/Roles.hpp"
#include "xnote/core/app/Handoff.hpp"
#include "xnote/core/app/Signals.hpp"
#include "xnote/core/app/Wiring.hpp"
#include "xnote/core/base/Roots.hpp"
#include "xnote/window/IWindow.hpp"
#include "xnote/core/app/Front.hpp"
#include "xnote/tty/ITerminal.hpp"
#include "xnote/window/Window.hpp"
#include "xnote/core/app/App.hpp"
#include <condition_variable>
#include <string_view>
#include <functional>
#include <stop_token>
#include <optional>
#include <iostream>
#include <utility>
#include <chrono>
#include <thread>
#include <memory>
#include <string>
#include <mutex>

// A second launch waits this long for a copy that is still starting (its record is written once its server listens)
static constexpr std::chrono::milliseconds HANDOFF_WAIT = std::chrono::milliseconds(5000);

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

void xnote::core::App::loop(const xnote::core::Service& service, xnote::window::IWindow* window, std::ostream& out, const std::function<void(void)>& started)
{
    service.start();
    if (started) started();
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

bool xnote::core::App::claimInstall_(std::optional<xnote::core::Handoff>& handoff)
{
    const xnote::core::Options& options = this->_options;

    handoff.emplace(xnote::core::Handoff::runtimeFolder(), xnote::core::Handoff::keyOf(options.base.value_or(xnote::core::install_roots(options).front())));

    const xnote::core::Claim claim = handoff->claim();

    if (claim == xnote::core::Claim::Taken) {
        const xnote::core::HandoffAnswer answer = handoff->contact(HANDOFF_WAIT);

        if (answer.reached) {
            std::cout << "xnote already runs on this install (pid " << answer.pid << "): " << (answer.focused ? "its window was raised." : "switch to it.") << std::endl;
            return false;
        }
        std::cerr << "xnote already runs on this install and does not answer: close it first." << std::endl;
        this->_exitCode = KO;
        return false;
    }
    if (claim == xnote::core::Claim::Unavailable) handoff.reset(); // no safe per-user folder: the app starts as before
    return true;
}

void xnote::core::App::serveFront_(xnote::core::Wiring& wiring, xnote::window::IWindow* window, xnote::tty::ITerminal* terminal, std::optional<xnote::core::Handoff>& handoff)
{
    // Ctrl+C or a termination signal ends the loop; the handlers are removed at the end (a second Ctrl+C kills at once)
    xnote::core::clear_stop_signal();
    xnote::core::install_stop_signals();
    xnote::core::watch_console_close([this]() {this->requestStop();}); // the console closes, the user logs off, the system shuts down
    try {
        const std::function<void(void)> published = [&wiring, &handoff]() {
            if (handoff.has_value()) (void)handoff->publish(wiring.server.getPort());
        };

        if (terminal != nullptr) this->runTerminal_(wiring, *terminal, published);
        else this->loop(wiring.service(), window, std::cout, published);
    } catch (...) {
        xnote::core::watch_console_close({});
        xnote::core::restore_stop_signals();
        throw;
    }
    xnote::core::watch_console_close({});
    wiring.finish();
    xnote::core::restore_stop_signals();
}

void xnote::core::App::runLocal_(void)
{
    const xnote::core::Options& options = this->_options;
    const bool wantsWindow = options.role == xnote::core::Role::App && !options.noWindow && options.windowChoice != "none";
    std::unique_ptr<xnote::tty::ITerminal> terminal;
    std::unique_ptr<xnote::window::IWindow> backend;
    std::optional<xnote::core::Handoff> handoff;

    // --tty: the terminal first, without one nothing is started. --window has no meaning there
    if (options.role == xnote::core::Role::Tty) {
        if (options.windowChoice != "auto") std::cerr << "--window is ignored with --tty" << std::endl;
        terminal = xnote::tty::make_terminal();
    }

    // Second launch of the same install (a window or the terminal; never the demo, the address-only run or the server): the running copy
    // raises its window and this one ends. The lock is held to the end of the run, so a copy that crashed leaves nothing behind
    if ((wantsWindow || terminal != nullptr) && !options.demo && !this->claimInstall_(handoff)) return;

    xnote::core::Wiring wiring(options, this->_assets, [this]() {this->requestStop();});
    xnote::window::WindowOptions windowOptions;

    // The window of the chain; a sensitive base is or may be opened (the picker lists sealed bases) unless the role says otherwise
    // (core/Front.hpp). No usable backend: the terminal when there is one (not asked to print the address), else the address
    if (wantsWindow) {
        windowOptions.sensitive = wiring.windowSensitive();
        backend = xnote::window::make_window(xnote::window::parse_choice(options.windowChoice), windowOptions);
    }
    if (terminal == nullptr && xnote::core::pick_front(options.role, options.noWindow, options.windowChoice, backend != nullptr, xnote::tty::is_terminal()) == xnote::core::Front::Terminal)
        terminal = xnote::tty::make_terminal();
    if (backend == nullptr && terminal == nullptr) handoff.reset(); // the address is printed: nothing to raise, another copy may run
    wiring.mount(terminal != nullptr ? "tty" : (backend != nullptr ? xnote::core::window_kind(backend->name()) : "none"), backend != nullptr ? backend->name() : "");

    // The second launch asks this route to raise the window; the record is written once the server listens
    if (handoff.has_value()) {
        xnote::window::IWindow* window = backend.get();

        wiring.server.setHandoff([&handoff, window](const std::string_view token) -> std::optional<std::pair<std::string, bool>> {
            if (!handoff->accepts(token)) return std::nullopt;
            return std::make_pair(xnote::core::Handoff::proof(token), window != nullptr && window->focus());
        });
    }

    this->serveFront_(wiring, backend.get(), terminal.get(), handoff);
}
