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
    #include "CoreType.hpp"       // xnote::core::Options, Service
    #include <condition_variable> // std::condition_variable_any
    #include <stop_token>         // std::stop_token
    #include <iostream>           // std::ostream
    #include <mutex>              // std::mutex

//----------------------------------------------------------------//
/* PROTOTYPE */

namespace xnote::window { // namespace start
class IWindow;
} // namespace end

namespace xnote::core { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class App {
    private:
        xnote::core::Options _options;
        int _exitCode = OK; // returned by main

        std::mutex _mutex;
        std::condition_variable_any _cv;
        bool _stop = false; // asked by requestStop, or by a signal seen by waitStop_

        // ---------- Pre-Function -------- //
        _cold bool waitStop_(const std::stop_token token = {}); // block until a stop is asked (true) or the token is (false)
        /* roles (the terminal UI comes with M3) */
        _cold void runLocal_(const bool window); // local server (the web UI mounted on it), then the window or the browser when asked; App and Serve roles

        // ------------ Function ---------- //
        _cold void runTty_(void) {throw utils::exception::ErrorException(utils::exception::InternalCode::UndefinedCall, "the terminal UI is not built yet");}; // terminal UI on the same services

    public:
        // ---------- Pre-Function -------- //
        void init(const int argc, const char* const argv[]); // parse the command line (None + Exit after --help)
        void run(void); // run the role picked by init
        _cold void loop(const xnote::core::Service& service, xnote::window::IWindow* window, std::ostream& out); // the run loop: start, open the window (none: print the address), wait for the stop, stop
        _cold void requestStop(void) noexcept; // from a signal watcher, the window, a wipe: ends the loop (thread safe)

        // ------------ Function ---------- //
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
