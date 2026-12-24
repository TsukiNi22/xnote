/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Journal.hpp

File Description:
##  MCP call log and inbox of proposals, kept in the base
\**************************************************************/

#ifndef JOURNAL_H
    #define JOURNAL_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <optional>        // std::optional
    #include <cstdint>         // std::int64_t, std::uint64_t
    #include <string>          // std::string
    #include <vector>          // std::vector

struct sqlite3;

namespace xnote::mcp { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// One line of the call log
struct Call {
    std::int64_t id = 0;
    std::int64_t date = 0; // unix time (ms)
    std::string tool;
    std::string args; // short: the title, id or query of the call, never a body
    std::string mode;
    std::string result; // ok, inbox, refused
    std::string note;
};

// One proposal waiting for the user
struct Proposal {
    std::int64_t id = 0;
    std::int64_t date = 0; // unix time (ms)
    std::string author;
    std::string kind; // create, edit
    std::string page; // id of the page to edit (empty for a creation)
    std::string title;
    std::uint64_t rev = 0; // revision of the page the proposal was made from
    std::string before; // Markdown body
    std::string after;
    std::vector<std::string> tags;
    std::string status = "pending"; // pending, accepted, refused
};

//----------------------------------------------------------------//
/* CLASS */

// The inbox and the call log of a base (tables of migration 4): they travel and are sealed with it
class Journal {
    public:
        // ---------- Pre-Function -------- //
        _cold static void log(sqlite3* db, const xnote::mcp::Call& call); // the last 1000 calls are kept
        _cold _nodiscard static std::vector<xnote::mcp::Call> calls(sqlite3* db, const std::size_t limit); // newest first
        _cold _nodiscard static std::int64_t add(sqlite3* db, const xnote::mcp::Proposal& proposal); // McpInboxFull above 200 pending
        _cold _nodiscard static std::vector<xnote::mcp::Proposal> proposals(sqlite3* db); // pending first, then newest
        _cold _nodiscard static std::optional<xnote::mcp::Proposal> get(sqlite3* db, const std::int64_t id);
        _cold static void resolve(sqlite3* db, const std::int64_t id, const std::string& status, const std::string& after); // of a pending one only

        // ------------ Operator ---------- //
        Journal& operator=(const Journal& other) = delete;
        Journal& operator=(Journal&& other) = delete;

        // ---------- Constructor --------- //
        Journal() = delete;

        Journal(const Journal& other) = delete;
        Journal(Journal&& other) = delete;

        // ----------- Destructor --------- //
        ~Journal() = delete;
};

} // namespace end
#endif /* JOURNAL_H */
