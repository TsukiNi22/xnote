/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 23/12/2026 by @author Tsukini

File Name:
##  @file Chars.hpp

File Description:
##  ASCII character classes of the notebook texts, the same whatever the locale
\**************************************************************/

#ifndef CHARS_H
    #define CHARS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _nodiscard
    #include <string_view>     // std::string_view
    #include <cstddef>         // std::size_t
    #include <string>          // std::string

namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

_hot _nodiscard inline bool isSpace(const char c)   {return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v';};
_hot _nodiscard inline bool isControl(const char c) {return static_cast<unsigned char>(c) < 0x20 || c == 0x7f;};

// The text without the spaces of its two ends
_nodiscard inline std::string trimmed(const std::string_view text)
{
    std::size_t begin = 0;
    std::size_t end = text.size();

    while (begin < end && isSpace(text[begin])) begin++;
    while (end > begin && isSpace(text[end - 1])) end--;
    return std::string(text.substr(begin, end - begin));
}

} // namespace end
#endif /* CHARS_H */
