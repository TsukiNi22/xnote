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
##  @file SearchType.hpp

File Description:
##  Types of the search engine: tiers, ranges, hits, results, queries, facets, status
\**************************************************************/

#ifndef SEARCHTYPE_H
    #define SEARCHTYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <cstdint> // std::int64_t, std::uint64_t
    #include <cstddef> // std::size_t
    #include <string>  // std::string
    #include <vector>  // std::vector
    #include <array>   // std::array
    #include <map>     // std::map

    //----------------------------------------------------------------//
    /* DEFINE */

    #define XNOTE_SEARCH_FIELDS 6 // title, alias, tags, heading, meta, body
    #define XNOTE_SEARCH_SLOTS 32 // index rows of one record: rowid = seq * 32 + slot
    #define XNOTE_SEARCH_RULES 1 // version of the extract rules (meta `search`)

namespace xnote::search { // namespace start
//----------------------------------------------------------------//
/* ENUM */

// Weakest first: a record's tier is the weakest tier of its words
enum class Tier: int {
    Fuzzy = 0,
    Substring = 1,
    Word = 2,
    Prefix = 3,
    Exact = 4,
};

//----------------------------------------------------------------//
/* STRUCT */

// [start, end) in UTF-16 code units of the text it goes with
struct Range {
    std::size_t start = 0;
    std::size_t end = 0;
};

// One field of a result, whole or as a snippet, with its highlights
struct Hit {
    std::string field;
    std::string text;
    std::vector<xnote::search::Range> ranges;
    bool cutBefore = false;
    bool cutAfter = false;
};

// One language view of a record: the six fields as written (`rows` of Extract)
struct Doc {
    int slot = 0;
    std::string lang; // "" for a record without languages
    std::array<std::string, XNOTE_SEARCH_FIELDS> fields;
};

struct Result {
    std::string kind;
    std::string id;
    std::uint64_t rev = 0;
    std::int64_t updated = 0; // unix ms
    std::int64_t seq = 0;
    std::string lang; // the language shown
    xnote::search::Tier tier = xnote::search::Tier::Fuzzy;
    double score = 0;
    double bm25 = 0; // lower is better (FTS5), with the language bonus
    xnote::search::Hit title;
    std::vector<xnote::search::Hit> highlights;
    std::vector<std::string> tags;
};

struct Query {
    std::string text; // `q` as given
    std::vector<std::string> kinds;
    std::string lang; // empty: the content settings of the base, else en
    std::size_t limit = 20;
    std::size_t offset = 0; // from the cursor
    bool group = false;
    std::size_t perGroup = 6;
};

struct Group {
    std::string kind;
    std::size_t count = 0;
    std::vector<xnote::search::Result> results;
};

struct TagCount {
    std::string tag;
    std::size_t count = 0;
};

struct Facets {
    std::map<std::string, std::size_t> kinds;
    std::vector<xnote::search::TagCount> tags;
};

// State of the index of one base (GET /b/{b}/search/status)
struct Status {
    std::string state = "ready"; // ready, building, stale, damaged
    int version = 0; // extract rules of the index
    std::size_t records = 0;
    std::size_t rows = 0;
    std::size_t terms = 0;
    std::size_t pending = 0; // records left by a rebuild
    int progress = 100; // percent of the records already indexed (below 100 only while building: the results are partial)
};

struct Results {
    std::vector<std::string> words; // folded
    std::vector<std::string> tags;  // folded
    std::vector<std::string> kinds;
    std::string lang;
    bool partial = false;
    std::vector<xnote::search::Result> results;
    std::vector<xnote::search::Group> groups;
    xnote::search::Facets facets;
    std::size_t total = 0;
    bool approx = false;
    bool orFallback = false;
    bool hasSuggestion = false;
    std::string suggestion;
    std::string completion;
    xnote::search::Status index;
    bool more = false; // a next page exists
};

// A word of the vocabulary and the number of index rows holding it
struct Term {
    std::string term;
    std::size_t df = 0;
};

} // namespace end
#endif /* SEARCHTYPE_H */
