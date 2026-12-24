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
##  @file Rules.hpp

File Description:
##  Text tool rules and results
\**************************************************************/

#ifndef RULES_H
    #define RULES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include <string_view>     // std::string_view
    #include <cstddef>         // std::size_t
    #include <string>          // std::string
    #include <vector>          // std::vector

namespace xnote::profiler::text { // namespace start
//----------------------------------------------------------------//
/* DEFINE */

    #define XNOTE_TEXT_LIMIT 5000  // characters a text tool run reads
    #define XNOTE_TEXT_RULES 200   // rules of one run
    #define XNOTE_TEXT_REGEX 200   // bytes of a user pattern

//----------------------------------------------------------------//
/* TYPE */

// One rule of a set: spelling, fuzzy, punctuation, word, regex, tone, length, emoji, greeting, paragraphs, hashtags,
// final, signature, expression, vocabulary
struct Rule {
    std::string id;
    std::string type;
    std::string from;                // word, regex
    std::string to;                  // word, regex ($1..$9)
    std::string value;               // tone, emoji, greeting, hashtags, signature, expression
    std::string list = "business";   // fuzzy: business, names, custom
    std::string words;               // fuzzy custom: "word" or "target => replacement", one per line or by commas
    std::vector<std::string> values; // vocabulary words, emojis of "often"
    std::size_t number = 0;          // length: words per sentence, paragraphs: sentences each (0 = default)
    double threshold = 38;           // fuzzy, percent
    bool flag = false;               // fuzzy: show only
    bool on = true;
    bool own = false;                // from a way of speaking
};

struct Hit {
    std::string rule;
    std::string type;
    std::string before;
    std::string after;
    std::string target; // fuzzy
    double score = 0;
    std::size_t distance = 0;
    bool flag = false;
    bool own = false;
};

struct RuleError {
    std::string rule;
    std::string message;
};

struct Result {
    std::string text;
    std::vector<xnote::profiler::text::Hit> hits;
    std::vector<xnote::profiler::text::RuleError> errors;
};

//----------------------------------------------------------------//
/* FUNCTION */

// Deterministic, no model, no network; a rule that fails is reported and leaves the text as it was
_cold _nodiscard xnote::profiler::text::Result apply(const std::string_view input, const std::vector<xnote::profiler::text::Rule>& rules);

} // namespace end
#endif /* RULES_H */
