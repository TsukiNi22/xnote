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
    #include <utils/utils.hpp> // _cold, _nodiscard, OK, utils::exception::* (ErrorException)
    #include "CoreType.hpp"    // xnote::core::Options

namespace xnote::core { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class App {
    private:
        xnote::core::Options _options;
        int _exitCode = OK; // returned by main

        // ------------ Function ---------- //
        /* roles (the run loop comes with the ROADMAP task 1.D, the terminal UI with M3) */
        _cold inline void runApp_(void)   {throw utils::exception::ErrorException(utils::exception::InternalCode::UndefinedCall, "the app role is not built yet");}; // local server, then a window (or the browser) on it
        _cold inline void runServe_(void) {throw utils::exception::ErrorException(utils::exception::InternalCode::UndefinedCall, "the serve role is not built yet");}; // local server only, until a signal
        _cold inline void runTty_(void)   {throw utils::exception::ErrorException(utils::exception::InternalCode::UndefinedCall, "the terminal UI is not built yet");}; // terminal UI on the same services

    public:
        // ---------- Pre-Function -------- //
        void init(const int argc, const char* const argv[]); // parse the command line (None + Exit after --help)
        void run(void); // run the role picked by init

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
