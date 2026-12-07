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
##  @file Similar.hpp

File Description:
##  Related records of a record and the section suggested for a new text, on the terms of the search index
\**************************************************************/

#ifndef SIMILAR_H
    #define SIMILAR_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>        // _hot, _nodiscard
    #include "../../storage/Base.hpp" // xnote::storage::Base
    #include "CompleteType.hpp"       // xnote::search::complete::RelatedList, Classified
    #include <string_view>            // std::string_view
    #include <cstddef>                // std::size_t
    #include <string>                 // std::string

    //----------------------------------------------------------------//
    /* DEFINE */

    #define XNOTE_CLASSIFY_TEXT_MAX (64 * 1024) // bytes of the text of classify

namespace xnote::search::complete { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M5-5B.md section 3. Built for one job on the base worker, keeps nothing between two calls
class Similar {
    private:
        const xnote::storage::Base& _base;

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard xnote::search::complete::RelatedList related(const std::string& kind, const std::string& id, const std::string& lang, const std::size_t limit) const; // StorageNotFound when the record is missing or deleted
        _hot _nodiscard xnote::search::complete::Classified classify(const std::string_view title, const std::string_view text) const; // section empty when no term is known

        // ------------ Operator ---------- //
        Similar& operator=(const Similar& other) = delete;
        Similar& operator=(Similar&& other) = delete;

        // ---------- Constructor --------- //
        Similar(const xnote::storage::Base& base): _base{base} { /* Nothing */ }; // an open base, on its worker
        Similar(const Similar& other) = delete;
        Similar(Similar&& other) = delete;

        // ----------- Destructor --------- //
        ~Similar() = default;
};

} // namespace end

#endif /* SIMILAR_H */
