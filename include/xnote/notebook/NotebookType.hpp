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
    #include "xnote/storage/StorageType.hpp" // xnote::storage::Record, Author
    #include <unordered_map>                 // std::unordered_map
    #include <cstdint>                       // std::uint64_t
    #include <cstddef>                       // std::size_t
    #include <string>                        // std::string
    #include <vector>                        // std::vector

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
    static constexpr std::size_t agenda = 5000;     // events or tasks of one calendar range
    static constexpr std::size_t backlinks = 2000;  // per page
    static constexpr int rangeDays = 366;           // of one calendar range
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
    std::string edge; // link, mention or template
    std::string date; // journal date, event date, task due date; empty otherwise
};

// What the calendar shows between two days
struct Range {
    std::vector<xnote::storage::Record> events; // overlapping the range
    std::vector<xnote::storage::Record> tasks; // due in the range
    std::vector<xnote::storage::Record> journal; // entries of the range
    bool truncated = false; // events or tasks were cut at Limits::agenda
    std::uint64_t rev = 0; // change number of the base when read
};

// GET /b/{b}/tasks parameters
struct TaskQuery {
    std::vector<std::string> states; // open, overdue, today, week, later, someday, done (union); empty = all
    std::string tag;
    std::string page; // id of a page
    std::string from; // due range, each bound optional
    std::string to;
    std::string today; // the day of the client
    std::string sort = "due"; // due, priority, title, created
};

// GET /b/{b}/journal parameters
struct JournalQuery {
    std::string from;
    std::string to;
    std::string tag;
    int mood = -1; // -1 = any
    bool ascending = false;
};

// Records sorted and filtered, with the change number they were read at
struct Found {
    std::vector<xnote::storage::Record> records;
    std::uint64_t rev = 0;
};

// POST /b/{b}/templates/{id}/use
struct UseRequest {
    std::string into; // pages or journal; empty = the first kind of the template
    std::string title;
    std::string date; // empty = today
    std::string time; // empty = now
    std::string lang; // empty = the default language
    std::string id; // page id wanted
    std::string data = "{}"; // JSON object: more members of the new record
    std::string defaultLang = "en";
    std::string today; // the day of the client
    bool dryRun = false;
    bool append = false; // the journal entry exists and the request carried If-Match
    std::uint64_t rev = 0; // If-Match
    xnote::storage::Author author;
};

// What a template use did
struct Used {
    xnote::storage::Record record; // the page or the entry written (empty id on a dry run)
    std::string kind; // pages or journal
    std::string data; // what would be written (dry run)
    bool created = false; // false: a journal entry appended to
    bool dry = false;
};

// Folded title -> record id of the page (see Links::fold)
using TitleIndex = std::unordered_map<std::string, std::string>;

} // namespace end
#endif /* NOTEBOOKTYPE_H */
