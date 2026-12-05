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
##  @file Text.hpp

File Description:
##  UTF-8 helpers of the terminal UI: decode, encode, cell width, fit and wrap
\**************************************************************/

#ifndef TEXT_H
    #define TEXT_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include <string_view>     // std::string_view
    #include <cstddef>         // std::size_t
    #include <string>          // std::string
    #include <vector>          // std::vector

namespace xnote::tty::text { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// One code point at pos (pos moves after it); a malformed byte gives U+FFFD and moves by one byte
_hot _nodiscard char32_t decode(const std::string_view text, std::size_t& pos);

// The UTF-8 bytes of a code point (U+FFFD when it is not a scalar value), appended to out
_hot void encode(const char32_t ch, std::string& out);

// Cells of a code point: 0 (combining), 1, or 2 (East Asian wide, emoji)
_hot _nodiscard int width(const char32_t ch);

_cold _nodiscard std::u32string decode_all(const std::string_view text);
_cold _nodiscard std::string encode_all(const std::u32string_view text);

// Cells of a text (no control characters)
_cold _nodiscard int cells(const std::string_view text);

// The text cut to `max` cells, with "…" as the last one when it was cut
_cold _nodiscard std::string fit(const std::string_view text, const int max);

// The text cut to `max` cells and padded with spaces to exactly `max` cells (right: aligned to the right)
_cold _nodiscard std::string pad(const std::string_view text, const int max, const bool right = false);

// Lines of at most `max` cells: breaks at spaces, a long word is cut; "\n" starts a new line; a tab is 4 spaces
_cold _nodiscard std::vector<std::string> wrap(const std::string_view text, const int max);

} // namespace end
#endif /* TEXT_H */
