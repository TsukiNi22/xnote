/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Embedded.cpp

File Description:
##  The embedded Tor, through tor_api
\**************************************************************/

#include "xnote/net/tor/Embedded.hpp"

#ifdef XNOTE_WITH_TOR
    #ifdef _WIN32
        #include <winsock2.h> // SOCKET, used by tor_api.h without including it
    #endif
    extern "C" { // the header of Tor has no guard of its own
    #include <tor_api.h> // tor_main_configuration_*, tor_run_main
    }
    #include <vector>    // std::vector
#endif

bool xnote::net::tor::isEmbedded(void)
{
    #ifdef XNOTE_WITH_TOR
        return true;
    #else
        return false;
    #endif
}

int xnote::net::tor::runEmbedded(_unused const int argc, _unused const char* const argv[])
{
    #ifdef XNOTE_WITH_TOR
        static char name[] = "tor";
        std::vector<char*> args{name};
        tor_main_configuration_t* configuration = tor_main_configuration_new();

        for (int i = 2; i < argc; ++i)
            args.push_back(const_cast<char*>(argv[i])); // xstyle: ignore LU-ARGS (the options are those of tor)
        if (configuration == nullptr || tor_main_configuration_set_command_line(configuration, static_cast<int>(args.size()), args.data()) != 0) return 1;
        const int code = tor_run_main(configuration);

        tor_main_configuration_free(configuration);
        return code;
    #else
        return 1;
    #endif
}
