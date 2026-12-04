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
##  @file Licenses.hpp

File Description:
##  Third-party code shipped in the binary and its licenses (--licenses)
\**************************************************************/

#ifndef LICENSES_H
    #define LICENSES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include "CoreType.hpp"    // xnote::core::ThirdParty
    #include <ostream>         // std::ostream
    #include <vector>          // std::vector

namespace xnote::core { // namespace start
//----------------------------------------------------------------//
/* PROTOTYPE */

_cold _nodiscard const std::vector<xnote::core::ThirdParty>& third_party(void); // code linked in the binary, with its license
_cold void print_licenses(std::ostream& os); // one line per third-party code

} // namespace end
#endif /* LICENSES_H */
