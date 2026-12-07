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
##  @file CompleteType.hpp

File Description:
##  Types of the completion, related items, classification and cross-base merge
\**************************************************************/

#ifndef COMPLETETYPE_H
    #define COMPLETETYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include "../SearchType.hpp" // xnote::search::Range, Result, Status, Tier
    #include <optional>          // std::optional
    #include <cstdint>           // std::int64_t, std::uint64_t
    #include <cstddef>           // std::size_t
    #include <string>            // std::string
    #include <vector>            // std::vector

    //----------------------------------------------------------------//
    /* DEFINE */

    #define XNOTE_COMPLETE_LIMIT 10     // items by default
    #define XNOTE_COMPLETE_LIMIT_MAX 50
    #define XNOTE_COMPLETE_VALUES 5000  // most recent records read by `value`
    #define XNOTE_COMPLETE_TEXT_MAX 200 // characters of a value
    #define XNOTE_RELATED_TERMS 14      // best terms of a record or a text
    #define XNOTE_RELATED_LIMIT_MAX 20
    #define XNOTE_RECENTS_MAX 8
    #define XNOTE_RECENTS_KEY_MAX 160   // bytes of a key

namespace xnote::search::complete { // namespace start

//----------------------------------------------------------------//
/* ENUM */

enum class Field: int {
    Word = 0,
    Title = 1,
    Tag = 2,
    Person = 3,
    Section = 4,
    Value = 5,
};

//----------------------------------------------------------------//
/* STRUCT */

// One line of a completion popup
struct Item {
    std::string text;
    std::optional<std::size_t> count; // none for `title`
    std::vector<xnote::search::Range> ranges; // UTF-16 of text: the part matched
    std::string kind; // `title` only
    std::string id;
    std::optional<xnote::search::Tier> tier;
};

// What `value` reads: one property of the records of one kind (`rows`: of one table)
struct ValueQuery {
    std::string kind;
    std::string table; // rows only
    std::vector<std::string> path; // the names of the dot path
};

// A record close to another one
struct Related {
    std::string kind;
    std::string id;
    std::uint64_t rev = 0;
    std::int64_t updated = 0; // unix ms
    std::string title;
    std::vector<std::string> tags;
    double score = 0; // 0..1
    std::vector<std::string> shared; // its terms among the terms of the source
};

struct RelatedList {
    std::vector<xnote::search::complete::Related> results;
    std::vector<std::string> terms; // the best terms of the source
};

struct Vote {
    std::string name; // a kind or a tag
    double score = 0; // 0..1
};

// The section suggested for a new text
struct Classified {
    std::string section; // empty: nothing known
    double confidence = 0;
    std::size_t known = 0; // terms of the text found in the base
    std::vector<xnote::search::complete::Vote> sections;
    std::vector<xnote::search::complete::Vote> tags;
};

// The answer of one base to a cross-base search, in the order of the bases
struct BaseAnswer {
    std::string base;
    std::vector<xnote::search::Result> results;
    std::size_t total = 0;
    bool approx = false;
    xnote::search::Status index;
};

// A result of the merged list and the base it comes from
struct Merged {
    std::string base;
    xnote::search::Result result;
};

} // namespace end

#endif /* COMPLETETYPE_H */
