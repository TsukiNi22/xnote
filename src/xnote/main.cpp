/**************************************************************\
Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file main.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

// <windows.h> before <utils/utils.hpp> (its macros break the headers of Windows)
#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN         // no winsock.h: the sockets of the server use winsock2.h
    #include <windows.h>                // GetConsoleOutputCP, SetConsoleOutputCP
#endif

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/net/tor/Embedded.hpp" // xnote::net::tor::runEmbedded
#include "xnote/core/app/App.hpp"

#include <string_view>
#include <exception>
#include <iostream>

#ifdef _WIN32
    namespace {
        // UTF-8 text on the console of the user while xnote runs, its code page given back at the end
        struct ConsoleUtf8 {
            const UINT page = GetConsoleOutputCP(); // 0: no console
            ConsoleUtf8()  {if (page != 0) (void)SetConsoleOutputCP(CP_UTF8);};
            ~ConsoleUtf8() {if (page != 0) (void)SetConsoleOutputCP(page);};
        };
    } // namespace
#endif

_cold int main(int argc, char* argv[])
{
    // the Tor client this binary carries, run by itself as a child process
    if (argc > 1 && std::string_view(argv[1]) == "--internal-tor") return xnote::net::tor::runEmbedded(argc, argv); // xstyle: ignore LU-ARGS (the options are those of tor)

    #ifdef _WIN32
        const ConsoleUtf8 console;
    #endif

    // Init core class ...
    xnote::core::App core;

    try {
        // Call to the main endpoint
        core.init(argc, argv);
        core.run();
    } catch (const utils::exception::IException& e) { // Custom error
        if (e.isNone() && e.getCode() == utils::exception::InternalCode::Exit) return OK; // Exit - no error
        std::cerr << e.formated() << std::endl;
        return KO;
    } catch (const std::exception& e) { // Standard error
        std::cerr << e.what() << std::endl;
        return KO;
    }
    return core.exit();
}
