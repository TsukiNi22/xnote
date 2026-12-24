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
##  @file Strength.hpp

File Description:
##  Strength estimate of a password
\**************************************************************/

#ifndef STRENGTH_H
    #define STRENGTH_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _nodiscard
    #include <string_view>     // std::string_view
    #include <vector>          // std::vector

namespace xnote::vault { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct Strength {
    double bits = 0; // estimated entropy, one decimal
    int score = 0; // 0 very weak to 4 excellent
    const char* label = "very_weak";
    std::vector<const char*> issues; // common, short, repeats, sequence, letters_only
};

//----------------------------------------------------------------//
/* FUNCTION */

// The estimation of the web page (web/js/views/vault/lib/00-logic.js), so both give the same verdict
_hot _nodiscard xnote::vault::Strength strength(const std::string_view password);

} // namespace end
#endif /* STRENGTH_H */
