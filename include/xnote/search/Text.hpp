/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 07/12/2026 by @author Tsukini

File Name:
##  @file Text.hpp

File Description:
##  Text tools of the search: fold (case, accents, ligatures, separators), tokens, phonetic key, Damerau-Levenshtein
\**************************************************************/

#ifndef TEXT_H
    #define TEXT_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _nodiscard
    #include <string_view>     // std::string_view
    #include <cstddef>         // std::size_t
    #include <string>          // std::string
    #include <vector>          // std::vector

    //----------------------------------------------------------------//
    /* DEFINE */

    #define XNOTE_SEARCH_TOKEN_MAX 64 // a longer token (a hash, base64) is never indexed

namespace xnote::search { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// A word of a prepared text: [s, e) in its folded characters
struct Word {
    std::size_t s = 0;
    std::size_t e = 0;
};

// "Éléphant_blanc.v2" -> "elephant blanc v2" with the UTF-16 position in the source of each folded character
struct Prepared {
    std::u32string text;             // folded, words separated by one space
    std::vector<std::size_t> map;    // per character of text: UTF-16 start of its source character
    std::vector<std::size_t> mapEnd; // per character of text: UTF-16 end of its source character
    std::vector<xnote::search::Word> words;
    std::u32string compact;          // text without the spaces
    std::vector<std::size_t> cmap;   // per character of compact: its index in text
};

//----------------------------------------------------------------//
/* CLASS */

// Every text of the index, of a query and of a highlight is cut here, so a word is always cut the same way
class Text {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static xnote::search::Prepared prepare(const std::string_view text); // UTF-8 in (an invalid byte is a separator)
        _hot _nodiscard static std::vector<std::string> tokens(const std::string_view text); // folded words (UTF-8), the ones over XNOTE_SEARCH_TOKEN_MAX characters dropped
        _hot _nodiscard static std::string fold(const std::string_view text); // the tokens joined by one space
        _hot _nodiscard static std::string phonetic(const std::string_view word); // French key of a folded word (POC 10-search.js)
        _hot _nodiscard static std::size_t damerau(const std::u32string_view a, const std::u32string_view b, const std::size_t max); // optimal string alignment, max + 1 when farther // xstyle: ignore LU-DISTANCE (not a distance between two points of a vector type)
        _hot _nodiscard static std::u32string toU32(const std::string_view text);
        _hot _nodiscard static std::string toUtf8(const std::u32string_view text);
        _hot _nodiscard static std::size_t utf16Length(const std::string_view text);
        _hot _nodiscard static std::size_t length(const std::string_view text); // characters (code points)

        // ------------ Operator ---------- //
        Text& operator=(const Text& other) = delete;
        Text& operator=(Text&& other) = delete;

        // ---------- Constructor --------- //
        Text() = delete;

        Text(const Text& other) = delete;
        Text(Text&& other) = delete;

        // ----------- Destructor --------- //
        ~Text() = delete;
};

} // namespace end
#endif /* TEXT_H */
