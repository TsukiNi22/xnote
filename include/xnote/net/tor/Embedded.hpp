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
##  @file Embedded.hpp

File Description:
##  The embedded Tor: "xnote --internal-tor <tor options>", built with XNOTE_WITH_TOR
\**************************************************************/

#ifndef EMBEDDED_H
    #define EMBEDDED_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

namespace xnote::net::tor { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard bool isEmbedded(void); // libtor is linked in this binary
_cold _nodiscard int runEmbedded(const int argc, const char* const argv[]); // argv[1] is "--internal-tor"; runs until the Tor stops

} // namespace end
#endif /* EMBEDDED_H */
