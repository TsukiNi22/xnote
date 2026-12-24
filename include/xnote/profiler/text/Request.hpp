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
##  @file Request.hpp

File Description:
##  Text tool: built-in sets and one request
\**************************************************************/

#ifndef REQUEST_H
    #define REQUEST_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <string_view>     // std::string_view
    #include <string>          // std::string

namespace xnote::profiler::text { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// The built-in rule sets as JSON: [{id, name: {en, fr}, group, rules}]
_cold _nodiscard std::string_view builtinSets(void);
// One run from JSON {text, rules | set, speech, mode: correct | style | both}, answered as JSON {text, hits, errors}.
// correct runs the rules, style the way of speaking with its typos, both the rules then the way of speaking without
// them. ProfilerInvalidRequest
_cold _nodiscard std::string rewrite(const std::string_view request);

} // namespace end
#endif /* REQUEST_H */
