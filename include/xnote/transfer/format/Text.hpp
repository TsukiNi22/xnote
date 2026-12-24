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
##  @file Text.hpp

File Description:
##  Markdown, HTML, compact text and CSV
\**************************************************************/

#ifndef TEXT_H
    #define TEXT_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/transfer/TransferType.hpp" // xnote::transfer::Dataset, File
    #include <string_view>                     // std::string_view
    #include <utility>                         // std::pair
    #include <string>                          // std::string
    #include <vector>                          // std::vector

namespace xnote::transfer::format::text { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// The readable view of a record, shared by Markdown, HTML, PDF and the compact text
_cold _nodiscard std::string title(const xnote::storage::Record& record); // never empty (the id last)
_cold _nodiscard std::string body(const xnote::storage::Record& record); // Markdown, empty when the record has none
_cold _nodiscard std::vector<std::pair<std::string, std::string>> details(const xnote::storage::Record& record); // the other members
_cold _nodiscard std::string document(const xnote::storage::Record& record); // "# title", body and details as Markdown

_cold _nodiscard std::vector<xnote::transfer::File> markdown(const xnote::transfer::Dataset& dataset); // <kind>/<title>.md
_cold _nodiscard std::vector<xnote::transfer::File> obsidian(const xnote::transfer::Dataset& dataset); // front matter, [[links]] of the relations
_cold _nodiscard xnote::transfer::File html(const xnote::transfer::Dataset& dataset); // one page without script, raw HTML of the notes disabled
_cold _nodiscard xnote::transfer::File compact(const xnote::transfer::Dataset& dataset); // one line per record, for an AI context
_cold _nodiscard std::vector<xnote::transfer::File> csv(const xnote::transfer::Dataset& dataset); // <kind>.csv, formulas neutralized
// Markdown files (a plain folder or an Obsidian vault) as notebook pages; other files are skipped with a warning
_cold _nodiscard xnote::transfer::Dataset readMarkdown(const std::vector<xnote::transfer::File>& files);

} // namespace end
#endif /* TEXT_H */
