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
##  @file App.hpp

File Description:
##  Core of the app: command line, role and run
\**************************************************************/

#ifndef APP_H
    #define APP_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>    // _cold, _nodiscard, OK, utils::exception::* (ErrorException)
    #include "../CoreType.hpp"    // xnote::core::Options, Service
    #include <condition_variable> // std::condition_variable_any
    #include <functional>         // std::function
    #include <stop_token>         // std::stop_token
    #include <iostream>           // std::ostream
    #include <optional>           // std::optional
    #include <utility>            // std::move
    #include <memory>             // std::shared_ptr
    #include <mutex>              // std::mutex

//----------------------------------------------------------------//
/* PROTOTYPE */

namespace xnote::window { // namespace start
class IWindow;
} // namespace end

namespace xnote::server { // namespace start
class IAssets;
} // namespace end

namespace xnote::tty { // namespace start
class ITerminal;
} // namespace end

namespace xnote::core { // namespace start
class Wiring;
class Handoff;

//----------------------------------------------------------------//
/* CLASS */

class App {
    private:
        xnote::core::Options _options;
        std::shared_ptr<xnote::server::IAssets> _assets; // the web UI of the run
        int _exitCode = OK; // returned by main

        std::mutex _mutex;
        std::condition_variable_any _cv;
        bool _stop = false; // asked by requestStop, or by a signal seen by waitStop_

        // ---------- Pre-Function -------- //
        _cold bool waitStop_(const std::stop_token token = {}); // block until a stop is asked (true) or the token is (false)
        /* roles */
        _cold void runLocal_(void); // every role: the second launch, the wiring, then the window, the terminal or the address (core/Front.hpp)
        _cold void runTerminal_(xnote::core::Wiring& wiring, xnote::tty::ITerminal& terminal, const std::function<void(void)>& started); // terminal UI on the same services (App-tty.cpp); the server runs beside it, the web UI can be opened from the address in the settings
        _cold _nodiscard bool claimInstall_(std::optional<xnote::core::Handoff>& handoff); // runLocal_: false when another copy of this install runs (this one ends)
        _cold void serveFront_(xnote::core::Wiring& wiring, xnote::window::IWindow* window, xnote::tty::ITerminal* terminal, std::optional<xnote::core::Handoff>& handoff); // runLocal_: the terminal or the window loop, between the stop handlers

    public:
        // ---------- Pre-Function -------- //
        void init(const int argc, const char* const argv[]); // parse the command line (None + Exit after --help)
        void run(void); // run the role picked by init
        _cold void loop(const xnote::core::Service& service, xnote::window::IWindow* window, std::ostream& out, const std::function<void(void)>& started = {}); // the run loop: start, `started` (the server listens), open the window (none: print the address), wait for the stop, stop
        _cold void requestStop(void) noexcept; // from a signal watcher, the window, a wipe: ends the loop (thread safe)

        // ------------ Function ---------- //
        /* setter */
        _cold inline void setAssets(std::shared_ptr<xnote::server::IAssets> assets) {this->_assets = std::move(assets);}; // before run: the files of the web UI

        /* getter */
        _cold _nodiscard inline const xnote::core::Options& getOptions(void) const {return this->_options;};
        _cold _nodiscard inline int exit(void) const                               {return this->_exitCode;};

        // ------------ Operator ---------- //
        App& operator=(const App& other) = delete;
        App& operator=(App&& other) = delete;

        // ---------- Constructor --------- //
        App() = default;
        App(const App& other) = delete;
        App(App&& other) = delete;

        // ----------- Destructor --------- //
        ~App() = default;
};

} // namespace end
#endif /* APP_H */
