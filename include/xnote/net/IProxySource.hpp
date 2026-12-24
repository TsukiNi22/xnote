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
##  @file IProxySource.hpp

File Description:
##  The proxy of a route, behind an interface (the embedded Tor, or a fake in the tests)
\**************************************************************/

#ifndef IPROXYSOURCE_H
    #define IPROXYSOURCE_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include <string>          // std::string

namespace xnote::net { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct TorStatus {
    bool available = false; // a Tor can be started
    bool running = false;
    int progress = 0; // bootstrap, percent
    std::string source; // "embedded", "system", empty
};

//----------------------------------------------------------------//
/* CLASS */

class IProxySource {
    public:
        // ---------- Pre-Function -------- //
        // Starts Tor when needed and waits for its bootstrap: socks5h://127.0.0.1:port. NetTorUnavailable
        _cold _nodiscard virtual std::string tor(void) = 0;
        _cold _nodiscard virtual xnote::net::TorStatus status(void) = 0;

        // ------------ Operator ---------- //
        IProxySource& operator=(const IProxySource& other) = delete;
        IProxySource& operator=(IProxySource&& other) = delete;

        // ---------- Constructor --------- //
        IProxySource() = default;

        IProxySource(const IProxySource& other) = delete;
        IProxySource(IProxySource&& other) = delete;

        // ----------- Destructor --------- //
        virtual ~IProxySource() = default;
};

} // namespace end
#endif /* IPROXYSOURCE_H */
