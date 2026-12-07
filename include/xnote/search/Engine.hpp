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
##  @file Engine.hpp

File Description:
##  Search of one base: FTS5 candidates in passes, tiers of the POC matcher, BM25, highlights, facets, suggestion
\**************************************************************/

#ifndef ENGINE_H
    #define ENGINE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>          // _hot, _nodiscard
    #include "../storage/Base.hpp"      // xnote::storage::Base
    #include "SearchType.hpp"           // xnote::search::Results, xnote::search::Query, xnote::search::Term
    #include <string_view>              // std::string_view
    #include <cstddef>                  // std::size_t
    #include <string>                   // std::string
    #include <vector>                   // std::vector

    //----------------------------------------------------------------//
    /* DEFINE */

    #define XNOTE_SEARCH_QUERY_MAX 256 // bytes of `q` after trimming
    #define XNOTE_SEARCH_WORDS_MAX 16
    #define XNOTE_SEARCH_TAGS_MAX 8
    #define XNOTE_SEARCH_PAGES_MAX 1000 // results reachable through the cursor
    #define XNOTE_SEARCH_COUNT_MAX 10000 // `total` stops here (approx)

namespace xnote::search { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// `q` cut into its parts
struct Parsed {
    std::vector<std::string> words; // folded
    std::vector<std::string> tags;  // folded, `#` dropped
    std::vector<std::string> kinds; // from in: and section:
    bool partial = false; // the last word is being typed
    std::string text; // the words joined: the query given to Match
};

//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M5-5A.md sections 3 and 6. Built for one job on the base worker, keeps nothing between two calls
class Engine {
    private:
        const xnote::storage::Base& _base;

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static xnote::search::Parsed parse(const std::string_view text); // SearchInvalidQuery (length, words, tags, control character)
        _hot _nodiscard xnote::search::Results search(const xnote::search::Query& query) const; // GET /b/{b}/search; SearchIndexDamaged
        _hot _nodiscard std::vector<xnote::search::Term> terms(const std::string_view prefix, const std::size_t limit) const; // vocabulary by df: word completion
        _hot _nodiscard std::vector<xnote::search::Result> titles(const std::string_view prefix, const std::vector<std::string>& kinds, const std::size_t limit) const; // prefix tier on title and alias only: [[ completion
        _hot _nodiscard std::vector<xnote::search::TagCount> tags(const std::string_view prefix, const std::size_t limit) const; // tags of the live records by count: # completion
        _hot _nodiscard std::string suggest(const std::string_view query) const; // "did you mean" ("" when nothing changes)

        // ------------ Operator ---------- //
        Engine& operator=(const Engine& other) = delete;
        Engine& operator=(Engine&& other) = delete;

        // ---------- Constructor --------- //
        Engine(const xnote::storage::Base& base): _base{base} { /* Nothing */ }; // an open base, on its worker

        Engine(const Engine& other) = delete;
        Engine(Engine&& other) = delete;

        // ----------- Destructor --------- //
        ~Engine() = default;
};

} // namespace end
#endif /* ENGINE_H */
