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

struct Author {
    std::string name = "user"; // the UI user, or the name given by an MCP client
    bool ai = false; // written by an AI (MCP): tagged in the history
};

struct Record {
    std::string id; // ULID (26 characters, sorted by creation time)
    std::string kind; // ex: pages, entities, entries (a-z, 0-9, _)
    std::string data; // JSON object (UTF-8)
    std::uint64_t rev = 0; // 1 = created, +1 per write
    std::int64_t created = 0; // unix time (ms)
    std::int64_t updated = 0; // unix time (ms)
    bool deleted = false;
};

struct Revision {
    std::string recordId;
    std::uint64_t rev = 0;
    xnote::storage::Author author;
    std::int64_t date = 0; // unix time (ms)
    xnote::storage::Op op = xnote::storage::Op::Create;
    std::string data; // full JSON snapshot after the write
};

struct Edge {
    std::string from; // record id
    std::string to; // record id, or a target that does not exist yet (ex: the title of a [[link]])
    std::string kind; // ex: link, relation
};

struct Query {
    std::string kind;
    std::string cursor; // id of the last record of the previous page (empty = from the start)
    std::size_t limit = 0; // 0 = no limit
    bool withDeleted = false;
};

struct Change {
    xnote::storage::Op op = xnote::storage::Op::Create;
    std::string id;
    std::string kind;
    std::uint64_t rev = 0;
    xnote::storage::Author author;
};

} // namespace end
#endif /* STORAGETYPE_H */
