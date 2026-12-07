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
##  @file Complete.hpp

File Description:
##  Completion of one base: words, titles, tags, people, sections and filter values
\**************************************************************/

#ifndef COMPLETE_H
    #define COMPLETE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>           // _hot, _nodiscard
    #include "../../storage/Base.hpp"    // xnote::storage::Base
    #include "CompleteType.hpp"          // xnote::search::complete::Item, Field, ValueQuery
    #include <string_view>               // std::string_view
    #include <optional>                  // std::optional
    #include <cstddef>                   // std::size_t
    #include <string>                    // std::string
    #include <vector>                    // std::vector

namespace xnote::search::complete { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M5-5B.md section 1. Built for one job on the base worker, keeps nothing between two calls
class Complete {
    private:
        const xnote::storage::Base& _base;

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static std::optional<xnote::search::complete::Field> field(const std::string_view name); // word, title, tag, person, section, value
        _hot _nodiscard static std::vector<std::string> path(const std::string_view prop); // 1 to 4 names of [A-Za-z0-9_-], 64 bytes; empty when invalid

        _hot _nodiscard std::vector<xnote::search::complete::Item> words(const std::string_view q, const std::size_t limit) const; // prefix terms of the last word, by df
        _hot _nodiscard std::vector<xnote::search::complete::Item> titles(const std::string_view q, const std::vector<std::string>& kinds, const std::size_t limit) const; // [[ links
        _hot _nodiscard std::vector<xnote::search::complete::Item> tags(const std::string_view q, const std::size_t limit) const; // # tags by records
        _hot _nodiscard std::vector<xnote::search::complete::Item> people(const std::string_view q, const std::size_t limit) const; // @ authors by records edited
        _hot _nodiscard std::vector<xnote::search::complete::Item> sections(const std::string_view q, const std::size_t limit) const; // indexed kinds by records
        _hot _nodiscard std::vector<xnote::search::complete::Item> values(const xnote::search::complete::ValueQuery& value, const std::string_view q, const std::size_t limit) const; // filter values

        // ------------ Operator ---------- //
        Complete& operator=(const Complete& other) = delete;
        Complete& operator=(Complete&& other) = delete;

        // ---------- Constructor --------- //
        Complete(const xnote::storage::Base& base): _base{base} { /* Nothing */ }; // an open base, on its worker
        Complete(const Complete& other) = delete;
        Complete(Complete&& other) = delete;

        // ----------- Destructor --------- //
        ~Complete() = default;
};

} // namespace end

#endif /* COMPLETE_H */
