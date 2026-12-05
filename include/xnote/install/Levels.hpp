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
##  @file Levels.hpp

File Description:
##  Levels of a base: presets, switches and the rules of each mode (SPEC "Levels")
\**************************************************************/

#ifndef LEVELS_H
    #define LEVELS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>   // _hot, _nodiscard
    #include "InstallType.hpp"   // CreateRequest
    #include <string_view>       // std::string_view

namespace xnote::install { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class Levels {
    public:
        // ---------- Pre-Function -------- //
                _hot _nodiscard static int resolve(const xnote::install::CreateRequest& request); // the level of the preset or of the switches; ApiBadRequest (unknown mode or preset), InstallInvalidLevel (rule of the mode)

        // ------------ Function ---------- //
        /* getter */
        _hot _nodiscard static inline bool isMode(const std::string_view mode) {return mode == "notebook" || mode == "profiler" || mode == "vault";}; // notebook, profiler, vault
        _hot _nodiscard static inline bool encrypted(const int level)          {return (level & XNOTE_LEVEL_ENCRYPTED) != 0;};
        _hot _nodiscard static inline bool sensitive(const int level)          {return (level & XNOTE_LEVEL_SENSITIVE) != 0;};

        // ------------ Operator ---------- //
        Levels& operator=(const Levels& other) = delete;
        Levels& operator=(Levels&& other) = delete;

        // ---------- Constructor --------- //
        Levels() = delete; // static helpers only

        Levels(const Levels& other) = delete;
        Levels(Levels&& other) = delete;

        // ----------- Destructor --------- //
        ~Levels() = default;
};

} // namespace end
#endif /* LEVELS_H */
