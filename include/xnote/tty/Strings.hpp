/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file Strings.hpp

File Description:
##  English and French texts of the terminal UI (the same keys in both, the web texts of 01b-tty-strings reworded for a terminal)
\**************************************************************/

#ifndef STRINGS_H
    #define STRINGS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>     // _cold, _nodiscard
    #include "TtyType.hpp"         // Lang
    #include <string_view>         // std::string_view
    #include <utility>             // std::pair
    #include <string>              // std::string
    #include <vector>              // std::vector

namespace xnote::tty { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class Strings {
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static std::string get(const xnote::tty::Lang lang, const std::string_view key); // the key itself when it is unknown
        _cold _nodiscard static std::string format(const xnote::tty::Lang lang, const std::string_view key, const std::vector<std::pair<std::string, std::string>>& values); // {name} replaced
        _cold _nodiscard static std::vector<std::string> keys(const xnote::tty::Lang lang); // sorted: both languages have the same ones
        _cold _nodiscard static bool parse(const std::string_view code, xnote::tty::Lang& lang); // en, fr (a region after '_' or '-' is ignored)

        // ------------ Function ---------- //
        _cold _nodiscard static inline const char* code(const xnote::tty::Lang lang) {return lang == xnote::tty::Lang::Fr ? "fr" : "en";}; // en, fr

        // ------------ Operator ---------- //
        Strings& operator=(const Strings& other) = delete;
        Strings& operator=(Strings&& other) = delete;

        // ---------- Constructor --------- //
        Strings() = delete;
        Strings(const Strings& other) = delete;
        Strings(Strings&& other) = delete;

        // ----------- Destructor --------- //
        ~Strings() = default;
};

} // namespace end
#endif /* STRINGS_H */
