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
##  @file StorageType.hpp

File Description:
##  Types of the storage: base kind and mode, author, record, revision, edge, query, change
\**************************************************************/

#ifndef STORAGETYPE_H
    #define STORAGETYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <cstdint> // std::uint8_t, std::uint64_t, std::int64_t
    #include <cstddef> // std::size_t
    #include <string>  // std::string
    #include <vector>  // std::vector

namespace xnote::storage { // namespace start
//----------------------------------------------------------------//
/* ENUM */

enum class BaseKind: std::uint8_t {
    Open, // SQLite file in WAL mode
    Sealed, // encrypted envelope, opened in memory (milestone M2)
};

enum class Mode: std::uint8_t {
    Notebook,
    Profiler,
    Vault,
};

enum class Op: std::uint8_t {
    Create,
    Update,
    Delete, // soft delete: the record stays in the history
    Revert, // new revision with the data of an older one
};

//----------------------------------------------------------------//
/* STRUCT */

// What a base folder shows without opening it for work: the clear part of a sealed base, the meta of an Open one
struct Peek {
    xnote::storage::BaseKind kind = xnote::storage::BaseKind::Open;
    xnote::storage::Mode mode = xnote::storage::Mode::Notebook;
    int level = 0; // encrypted (1) + sensitive (2)
    std::string alias; // sealed only (clear)
    std::string displayName; // sealed only (clear), empty = none
    std::string name; // Open only, empty for a sealed base
    std::string owner; // Open only
    std::string created; // Open only: unix time (ms) as text
    int maxFailures = -1; // sealed only (clear): failures allowed before the self-destruct, 0 = off; -1 = not known
};

struct Author {
    std::string name = "user"; // the UI user, or the name given by an MCP client
    bool ai = false; // written by an AI (MCP): tagged in the history
};

struct Ref {
    std::string kind; // ex: pages, entities, entries (a-z, 0-9, _, 1 to 32 characters)
    std::string id; // unique inside its kind: given by the client or a ULID (A-Z, a-z, 0-9, . _ -, 1 to 128 characters)
};

struct Record {
    std::string kind;
    std::string id;
    std::string data; // JSON object (UTF-8)
    std::uint64_t rev = 0; // 1 = created, +1 per write
    std::int64_t created = 0; // unix time (ms)
    std::int64_t updated = 0; // unix time (ms)
    bool deleted = false;
};

struct Revision {
    std::string kind;
    std::string id;
    std::uint64_t rev = 0;
    xnote::storage::Author author;
    std::int64_t date = 0; // unix time (ms)
    xnote::storage::Op op = xnote::storage::Op::Create;
    std::string data; // full JSON snapshot after the write ("null" after a delete)
};

struct Edge {
    xnote::storage::Ref from;
    xnote::storage::Ref to; // may not exist yet (ex: the slug of a [[link]] to a page not written)
    std::string kind; // ex: link, relation
};

struct Query {
    std::string kind;
    std::string cursor{}; // Page::next of the previous page (empty = from the start)
    std::size_t limit = 0; // 0 = no limit
    bool withDeleted = false;
    std::string prefix{}; // only the ids that start with it (ASCII ids): a table's rows are `<table>.<row>`; empty = every id
};

struct Page {
    std::vector<xnote::storage::Record> records; // in creation order
    std::string next; // cursor of the next page (empty = last page)
    std::uint64_t rev = 0; // change number of the base when read
};

struct Change {
    xnote::storage::Op op = xnote::storage::Op::Create;
    std::string kind;
    std::string id;
    std::uint64_t rev = 0; // revision of the record after the write
    std::uint64_t number = 0; // change number of the base (+1 per committed write)
    xnote::storage::Author author;
};

} // namespace end
#endif /* STORAGETYPE_H */
