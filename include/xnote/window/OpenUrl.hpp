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
##  @file OpenUrl.hpp

File Description:
##  Open an address with the default browser of the system (platform file: linux/ or windows/)
\**************************************************************/

#ifndef OPENURL_H
    #define OPENURL_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <string_view>     // std::string_view
    #include <string>          // std::string

namespace xnote::window { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// Only http:// and https:// addresses of URL characters (no space, quote or control character): WindowInvalidUrl
_cold _nodiscard bool valid_url(const std::string_view url);

// xdg-open on Linux, ShellExecuteW on Windows: the browser is not a child of xnote and stays open when xnote stops
// Throws WindowInvalidUrl (valid_url) or WindowOpenFailed; returns once the system took the request
_cold void open_url(const std::string& url);

} // namespace end
#endif /* OPENURL_H */
