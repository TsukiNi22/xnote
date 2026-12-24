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
##  @file Engine.hpp

File Description:
##  Text tool: run, hits and words
\**************************************************************/

#ifndef ENGINE_H
    #define ENGINE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include "Rules.hpp"       // xnote::profiler::text::Rule, Result
    #include <string_view>     // std::string_view
    #include <string>          // std::string

namespace xnote::profiler::text { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// The text of one run while its rules change it
class Engine {
    private:
        std::u32string _text;
        xnote::profiler::text::Result _result;
        const xnote::profiler::text::Rule* _rule = nullptr; // the rule running

        // ---------- Pre-Function -------- //
        /* tools */
        _hot void hit_(const std::u32string_view before, const std::u32string_view after);
        _hot void splice_(const std::size_t from, const std::size_t length, const std::u32string_view next); // a hit when the text changes
        _hot void words_(const std::u32string_view from, const std::u32string_view to); // whole words, any case, the capital kept
        _hot void append_(const std::u32string_view block, const bool before);

        /* rules */
        _cold void spelling_(void);
        _cold void punctuation_(void);
        _cold void fuzzy_(void);
        _cold void regex_(void);
        _cold void tone_(void);
        _cold void length_(void);
        _cold void emoji_(void);
        _cold void greeting_(void);
        _cold void paragraphs_(void);
        _cold void hashtags_(void);
        _cold void final_(void);
        _cold void signature_(void);
        _cold void expression_(void);
        _cold void vocabulary_(void);

    public:
        // ---------- Pre-Function -------- //
        _cold void run(const xnote::profiler::text::Rule& rule); // an unknown type does nothing
        _cold _nodiscard xnote::profiler::text::Result result(void); // the text, the hits and the errors

        // ------------ Operator ---------- //
        Engine& operator=(const Engine& other) = delete;
        Engine& operator=(Engine&& other) = delete;

        // ---------- Constructor --------- //
        Engine(const std::string_view input); // XNOTE_TEXT_LIMIT characters are read
        Engine(const Engine& other) = delete;
        Engine(Engine&& other) = delete;

        // ----------- Destructor --------- //
        ~Engine() = default;
};

} // namespace end
#endif /* ENGINE_H */
