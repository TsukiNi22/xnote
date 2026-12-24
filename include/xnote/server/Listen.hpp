/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Listen.hpp

File Description:
##  Option of a listening socket
\**************************************************************/

#ifndef LISTEN_H
    #define LISTEN_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

namespace xnote::server { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// SOL_SOCKET option set on every listening socket. Linux: SO_REUSEADDR (a restart does not wait). Windows: SO_EXCLUSIVEADDRUSE
// (SO_REUSEADDR would let another program take the port)
_cold _nodiscard int listen_option(void) noexcept;

} // namespace end
#endif /* LISTEN_H */
