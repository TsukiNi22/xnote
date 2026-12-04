/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file NotebookType.hpp

File Description:
##  Types of the Notebook: limits, link, backlink
\**************************************************************/

#ifndef NOTEBOOKTYPE_H
    #define NOTEBOOKTYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <unordered_map> // std::unordered_map
    #include <cstddef>       // std::size_t
    #include <string>        // std::string

namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// Limits of the data sent by the UI or an MCP client (NotebookLimit when one is passed)
struct Limits {
    static constexpr std::size_t json = 4u << 20;   // bytes of one record
    static constexpr std::size_t depth = 32;        // nesting of objects and arrays
    static constexpr std::size_t title = 200;       // bytes
    static constexpr std::size_t folder = 100;      // bytes
    static constexpr std::size_t body = 1u << 20;   // bytes of one body (journal: journalBody)
    static constexpr std::size_t journalBody = 256u << 10;
    static constexpr std::size_t tags = 64;         // per record
    static constexpr std::size_t tag = 64;          // bytes
    static constexpr std::size_t authors = 32;      // per page
    static constexpr std::size_t name = 80;         // bytes of an author name
    static constexpr std::size_t languages = 16;    // per page, the source one included
    static constexpr std::size_t links = 2000;      // [[links]] read per record
    static constexpr std::size_t templateId = 64;   // bytes
};

// One [[target#heading|alias]] of a body
struct Link {
    std::string target; // title (or id) of the page, trimmed
    std::string heading; // after the '#', empty when none
    std::string alias; // after the '|', empty when none
};

// A record that links to a page
struct Backlink {
    std::string id; // record id of the source
    std::string kind; // pages or journal
    std::string title; // title of the page, date of the journal entry
};

// Folded title -> record id of the page (see Links::fold)
using TitleIndex = std::unordered_map<std::string, std::string>;

} // namespace end
#endif /* NOTEBOOKTYPE_H */
