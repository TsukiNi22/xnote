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
##  @file Schema.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/Schema.hpp"
#include "xnote/storage/Sql.hpp"
#include <string_view>
#include <sqlite3.h>
#include <cstddef>
#include <string>
#include <vector>

/* ------------------------------- migrations ------------------------------- */

namespace {

// 1: meta, records (seq = creation order, unique kind + id), revisions (full snapshots), edges (kind + id on both ends)
constexpr std::string_view MIGRATION_1 = R"sql(
CREATE TABLE meta (
    key TEXT PRIMARY KEY NOT NULL,
    value
) WITHOUT ROWID;
CREATE TABLE records (
    seq INTEGER PRIMARY KEY,
    kind TEXT NOT NULL,
    id TEXT NOT NULL,
    data TEXT NOT NULL,
    rev INTEGER NOT NULL,
    created INTEGER NOT NULL,
    updated INTEGER NOT NULL,
    deleted INTEGER NOT NULL DEFAULT 0,
    UNIQUE (kind, id)
);
CREATE TABLE revisions (
    seq INTEGER NOT NULL REFERENCES records(seq) ON DELETE CASCADE,
    rev INTEGER NOT NULL,
    author TEXT NOT NULL,
    ai INTEGER NOT NULL DEFAULT 0,
    date INTEGER NOT NULL,
    op INTEGER NOT NULL,
    data TEXT NOT NULL,
    PRIMARY KEY (seq, rev)
) WITHOUT ROWID;
CREATE TABLE edges (
    from_kind TEXT NOT NULL,
    from_id TEXT NOT NULL,
    kind TEXT NOT NULL,
    to_kind TEXT NOT NULL,
    to_id TEXT NOT NULL,
    PRIMARY KEY (from_kind, from_id, kind, to_kind, to_id)
) WITHOUT ROWID;
CREATE INDEX edges_to ON edges (to_kind, to_id);
INSERT INTO meta (key, value) VALUES ('change', 0);
)sql";


// 2 (M4, blobs): one row per file of <base folder>/blobs, the dedup hash in hex (SHA-256, or HMAC-SHA-256 on a sealed base)
constexpr std::string_view MIGRATION_2 = R"sql(
CREATE TABLE blobs (
    id TEXT PRIMARY KEY NOT NULL,
    size INTEGER NOT NULL,
    mime TEXT NOT NULL,
    hash TEXT NOT NULL UNIQUE,
    created INTEGER NOT NULL
) WITHOUT ROWID;
)sql";

}

/* ------------------------------- Schema ------------------------------- */

const std::vector<std::string_view>& xnote::storage::Schema::getMigrations(void)
{
    static const std::vector<std::string_view> migrations = {
        MIGRATION_1,
        MIGRATION_2,
    };

    return migrations;
}

int xnote::storage::Schema::getVersion(sqlite3* db)
{
    xnote::storage::Statement statement(db, "PRAGMA user_version");

    if (!statement.step()) _unlikely return 0;
    return static_cast<int>(statement.integer(0));
}

std::size_t xnote::storage::Schema::migrate(sqlite3* db)
{
    const std::vector<std::string_view>& migrations = xnote::storage::Schema::getMigrations();
    const int latest = xnote::storage::Schema::getLatest();
    int version = xnote::storage::Schema::getVersion(db);
    std::size_t count = 0;

    if (version > latest) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSchemaTooNew, "schema " + std::to_string(version) + ", this xnote knows " + std::to_string(latest));
    if (version < 0) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid, "negative schema version");
    for (; version < latest; ++version, ++count) {
        xnote::storage::Transaction transaction(db);

        xnote::storage::sql::exec(db, migrations[static_cast<std::size_t>(version)]);
        xnote::storage::sql::exec(db, "PRAGMA user_version = " + std::to_string(version + 1));
        transaction.commit();
    }
    return count;
}
