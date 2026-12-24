/**************************************************************\
Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file main.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/net/tor/Embedded.hpp" // xnote::net::tor::runEmbedded
#include "xnote/core/app/Console.hpp"
#include "xnote/core/app/App.hpp"
#include "xnote/ui/Assets.hpp"

#include <string_view>
#include <exception>
#include <iostream>
#include <memory>

_cold int main(int argc, char* argv[])
{
    // the Tor client this binary carries, run by itself as a child process
    if (argc > 1 && std::string_view(argv[1]) == "--internal-tor") return xnote::net::tor::runEmbedded(argc, argv); // xstyle: ignore LU-ARGS (the options are those of tor)

    const xnote::core::ConsoleUtf8 console;

    // Init core class ...
    xnote::core::App core;

    try {
        // Call to the main endpoint
        core.init(argc, argv);
        core.setAssets(std::make_shared<xnote::ui::Assets>());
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
