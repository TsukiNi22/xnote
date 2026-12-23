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
##  @file Match.hpp

File Description:
##  Port of the POC matcher (web/js/core/search/10a-match.js): tiers, c2dmp typos, threshold, ranges in the source text
\**************************************************************/

#ifndef MATCH_H
    #define MATCH_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _nodiscard
    #include "SearchType.hpp"  // xnote::search::Tier, xnote::search::Range
    #include "Text.hpp"        // xnote::search::Prepared
    #include <string_view>     // std::string_view
    #include <optional>        // std::optional
    #include <string>          // std::string
    #include <vector>          // std::vector
    #include <map>             // std::map

namespace xnote::search { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// One field given to rank(): its name, its tier weight (title 1 ... body 0.62) and its text as written
struct FieldText {
    std::string key;
    double weight = 1;
    std::string text;
};

// A query part against one text
struct Score {
    xnote::search::Tier tier = xnote::search::Tier::Fuzzy;
    double score = 0;
    std::vector<xnote::search::Range> ranges; // UTF-16 of the source text
};

// A record against a query
struct Ranked {
    xnote::search::Tier tier = xnote::search::Tier::Fuzzy;
    double score = 0;
    std::string field; // the field that decided
    std::map<std::string, std::vector<xnote::search::Range>> ranges; // per field key
    std::vector<std::size_t> fuzzyWords; // index of the query words found only as typos
};

//----------------------------------------------------------------//
/* CLASS */

// No base needed: the engine ranks its candidates with it, 5.B ranks the palette entries that are not records
class Match {
    public:
        static constexpr double THRESHOLD = 0.3;
        static constexpr double FUZZY_MIN = 0.38;  // c2dmp similarity under which two words are not "a typo of each other"
        static constexpr double COMMON_MIN = 0.75; // share of the characters of the query that must exist in the word

        // ---------- Pre-Function -------- //
        _hot _nodiscard static std::optional<xnote::search::Ranked> rank(const std::vector<xnote::search::FieldText>& fields, const std::string_view query, const double threshold = THRESHOLD, const bool fuzzy = true); // nullopt under the threshold; every word must be found (AND)
        _hot _nodiscard static std::optional<xnote::search::Score> match(const std::string_view query, const std::string_view text); // one text of weight 1
        _hot _nodiscard static double similarity(const std::u32string_view query, const std::u32string_view word); // 0..1, folded words
        _hot _nodiscard static double weight(const std::string_view field); // tier weight of a field name (0.7 when unknown)
        _hot _nodiscard static std::string tierName(const xnote::search::Tier tier);

        // ------------ Operator ---------- //
        Match& operator=(const Match& other) = delete;
        Match& operator=(Match&& other) = delete;

        // ---------- Constructor --------- //
        Match() = delete;

        Match(const Match& other) = delete;
        Match(Match&& other) = delete;

        // ----------- Destructor --------- //
        ~Match() = delete;
};

} // namespace end
#endif /* MATCH_H */
