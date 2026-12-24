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
##  @file Unicode.hpp

File Description:
##  Code point classes of the text rules
\**************************************************************/

#ifndef UNICODE_H
    #define UNICODE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _nodiscard

namespace xnote::profiler::text { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// Classes of a code point for the text rules: Latin, Greek and Cyrillic cases, the other scripts count as letters

_hot _nodiscard inline bool isDigit(const char32_t c) {return c >= U'0' && c <= U'9';};
_hot _nodiscard inline bool isSpace(const char32_t c) {return c == U' ' || c == U'\n' || c == U'\t' || c == U'\r' || c == 0xA0 || c == 0x202F;};
// pictographs, with the variation selector that follows them
_hot _nodiscard inline bool isEmoji(const char32_t c) {return (c >= 0x1F000 && c <= 0x1FAFF) || (c >= 0x2600 && c <= 0x27BF) || (c >= 0x2B00 && c <= 0x2BFF) || (c >= 0x2300 && c <= 0x23FF) || c == 0xFE0F;};
_hot _nodiscard inline bool isLetter(const char32_t c)
{
    if (c < 0x80) return (c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z');
    if (c < 0xC0) return c == 0xAA || c == 0xB5 || c == 0xBA;
    if (c == 0xD7 || c == 0xF7) return false;
    return c < 0x2000 || (c > 0x303F && c < 0xD800) || (c >= 0x20000 && c < 0x40000);
}
_hot _nodiscard inline bool isWord(const char32_t c)  {return isLetter(c) || isDigit(c) || c == U'_';};
_hot _nodiscard inline char32_t toUpper(const char32_t c)
{
    if ((c >= U'a' && c <= U'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7) || (c >= 0x3B1 && c <= 0x3C9 && c != 0x3C2) || (c >= 0x430 && c <= 0x44F)) return c - 0x20;
    if (c == 0xFF) return 0x178;
    if (((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177)) && (c & 1) != 0) return c - 1;
    if (((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) && (c & 1) == 0) return c - 1;
    return c;
}
_hot _nodiscard inline char32_t toLower(const char32_t c)
{
    if ((c >= U'A' && c <= U'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) || (c >= 0x391 && c <= 0x3A9 && c != 0x3A2) || (c >= 0x410 && c <= 0x42F)) return c + 0x20;
    if (c == 0x178) return 0xFF;
    if (((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177)) && (c & 1) == 0) return c + 1;
    if (((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) && (c & 1) != 0) return c + 1;
    return c;
}
_hot _nodiscard inline bool isLower(const char32_t c) {return isLetter(c) && toUpper(c) != c;};

} // namespace end
#endif /* UNICODE_H */
