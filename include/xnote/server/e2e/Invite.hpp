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
##  @file Invite.hpp

File Description:
##  What the terminal shows to pair a device: the address, the code and a QR code of both
\**************************************************************/

#ifndef INVITE_H
    #define INVITE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <string_view>     // std::string_view
    #include <string>          // std::string

namespace xnote::server::e2e { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// The code travels in the fragment of the url, which a browser never sends. qr: with the drawing (a terminal, black on white)
_cold _nodiscard std::string invite_text(const std::string_view url, const std::string_view code, const bool qr);

} // namespace end
#endif /* INVITE_H */
