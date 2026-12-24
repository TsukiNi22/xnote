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
#include <cstdint>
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

// 3 (M5, search): the contentless FTS5 index (one row per record and language), its rows, the vocabulary with its phonetic
// key and trigrams, kept by triggers on records through the SQL functions of xnote::search::Functions (docs/dev/api/M5-5A.md).
// MCP (M10): the call log and the proposals waiting for the user
constexpr std::string_view MIGRATION_4 = R"sql(
CREATE TABLE mcp_log (id INTEGER PRIMARY KEY, date INTEGER NOT NULL, tool TEXT NOT NULL, args TEXT NOT NULL, mode TEXT NOT NULL, result TEXT NOT NULL, note TEXT NOT NULL);
CREATE TABLE inbox (id INTEGER PRIMARY KEY, date INTEGER NOT NULL, author TEXT NOT NULL, kind TEXT NOT NULL CHECK (kind IN ('create', 'edit')), page TEXT NOT NULL,
    title TEXT NOT NULL, rev INTEGER NOT NULL, before TEXT NOT NULL, after TEXT NOT NULL, tags TEXT NOT NULL, status TEXT NOT NULL DEFAULT 'pending');
)sql";

// A trigger may not write an FTS5 table while trusted_schema is OFF: the triggers write search_queue, which
// xnote::search::Index::flush moves into search and search_grams (in order) before every search and after the writes
constexpr std::string_view MIGRATION_3_TABLES = R"sql(
CREATE VIRTUAL TABLE IF NOT EXISTS search USING fts5(title, alias, tags, heading, meta, body,
    content = '', contentless_delete = 1, tokenize = 'unicode61 remove_diacritics 2', prefix = '2 3');
CREATE TABLE IF NOT EXISTS search_rows (row INTEGER PRIMARY KEY, seq INTEGER NOT NULL, lang TEXT NOT NULL);
CREATE INDEX IF NOT EXISTS search_rows_seq ON search_rows (seq);
CREATE TABLE IF NOT EXISTS search_terms (id INTEGER PRIMARY KEY, term TEXT NOT NULL UNIQUE, df INTEGER NOT NULL, phon TEXT NOT NULL);
CREATE INDEX IF NOT EXISTS search_terms_phon ON search_terms (phon);
CREATE VIRTUAL TABLE IF NOT EXISTS search_grams USING fts5(term, content = '', contentless_delete = 1, tokenize = 'trigram remove_diacritics 1');
CREATE TABLE IF NOT EXISTS search_delta (term TEXT PRIMARY KEY NOT NULL, delta INTEGER NOT NULL, phon TEXT NOT NULL, fresh INTEGER NOT NULL DEFAULT 0) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS search_queue (id INTEGER PRIMARY KEY, target INTEGER NOT NULL, row INTEGER NOT NULL, op INTEGER NOT NULL,
    title TEXT, alias TEXT, tags TEXT, heading TEXT, meta TEXT, body TEXT);
DELETE FROM search_rows;
DELETE FROM search_terms;
DELETE FROM search_delta;
DELETE FROM search_queue;
INSERT INTO search (search) VALUES ('delete-all');
INSERT INTO search_grams (search_grams) VALUES ('delete-all');
INSERT INTO meta (key, value) VALUES ('search', 1) ON CONFLICT (key) DO UPDATE SET value = 1;
DELETE FROM meta WHERE key = 'search_rebuild';
)sql";

// The delta of the vocabulary written in search_delta, applied to search_terms; the trigrams of the new and removed terms queued
constexpr std::string_view MIGRATION_3_APPLY = R"sql(
UPDATE search_delta SET fresh = 1 WHERE delta > 0 AND term NOT IN (SELECT term FROM search_terms);
INSERT INTO search_terms (term, df, phon) SELECT term, delta, phon FROM search_delta WHERE fresh = 1;
UPDATE search_terms SET df = df + (SELECT d.delta FROM search_delta d WHERE d.term = search_terms.term) WHERE term IN (SELECT term FROM search_delta WHERE fresh = 0);
INSERT INTO search_queue (target, row, op, title) SELECT 1, t.id, 1, t.term FROM search_terms t JOIN search_delta d ON d.term = t.term WHERE d.fresh = 1;
INSERT INTO search_queue (target, row, op) SELECT 1, t.id, 0 FROM search_terms t JOIN search_delta d ON d.term = t.term WHERE t.df <= 0;
DELETE FROM search_terms WHERE df <= 0 AND term IN (SELECT term FROM search_delta);
DELETE FROM search_delta;
)sql";

// The index starts empty: a base with records is marked as building, and its worker fills it in steps between the requests
// (Index::rebuild, resumed from meta.search_rebuild after a crash or a restart): the migration itself stays short at any size
constexpr std::string_view MIGRATION_3_BUILD = R"sql(
INSERT INTO meta (key, value) SELECT 'search_rebuild', -1 WHERE EXISTS (SELECT 1 FROM records);
)sql";

// $ = old, new or r: the table of a row (its columns), else NULL
std::string parent_of(const std::string& side)
{
    return "CASE WHEN " + side + ".kind = 'rows' THEN (SELECT t.data FROM records t WHERE t.kind = 'tables' AND t.id = json_extract(" + side + ".data, '$.table') AND t.deleted = 0) END";
}

// The arguments of xn_search_doc for one side; an old record not in the index counts as deleted
std::string doc_args(const std::string& side, const bool old)
{
    const std::string deleted = old ? "(" + side + ".deleted OR NOT EXISTS (SELECT 1 FROM search_rows WHERE seq = " + side + ".seq))" : side + ".deleted";

    return side + ".kind, " + side + ".id, " + side + ".data, " + deleted + ", " + parent_of(side);
}

// The index rows of a record queued and listed in search_rows; `from` = "records r, " for a fill, "" in a trigger
std::string add_rows(const std::string& side, const std::string& from, const std::string& where)
{
    const std::string doc = "json_each(xn_search_doc(" + doc_args(side, false) + "))";

    return "INSERT INTO search_queue (target, row, op, title, alias, tags, heading, meta, body) SELECT 0, " + side + ".seq * 32 + (value ->> 'slot'), 1, value ->> 'title', value ->> 'alias', value ->> 'tags', value ->> 'heading', value ->> 'meta', value ->> 'body' FROM " + from + doc + where + ";\n"
        + "INSERT INTO search_rows (row, seq, lang) SELECT " + side + ".seq * 32 + (value ->> 'slot'), " + side + ".seq, value ->> 'lang' FROM " + from + doc + where + ";\n";
}

std::string remove_rows(void)
{
    return "INSERT INTO search_queue (target, row, op) SELECT 0, row, 0 FROM search_rows WHERE seq = old.seq ORDER BY row;\nDELETE FROM search_rows WHERE seq = old.seq;\n";
}

std::string delta(const std::string& old_args, const std::string& new_args)
{
    return "INSERT INTO search_delta (term, delta, phon) SELECT value ->> 0, value ->> 1, value ->> 2 FROM json_each(xn_search_diff(" + old_args + ", " + new_args + "));\n";
}

const std::string NONE = "NULL, NULL, NULL, 1, NULL"; // no old (or no new) side

const std::string& migration_3(void)
{
    static const std::string text = std::string(MIGRATION_3_TABLES)
        + std::string(MIGRATION_3_BUILD)
        + "CREATE TRIGGER IF NOT EXISTS search_insert AFTER INSERT ON records BEGIN\n" + delta(NONE, doc_args("new", false)) + add_rows("new", "", "") + std::string(MIGRATION_3_APPLY) + "END;\n"
        + "CREATE TRIGGER IF NOT EXISTS search_update AFTER UPDATE OF kind, id, data, deleted ON records BEGIN\n" + delta(doc_args("old", true), doc_args("new", false)) + remove_rows() + add_rows("new", "", "") + std::string(MIGRATION_3_APPLY) + "END;\n"
        + "CREATE TRIGGER IF NOT EXISTS search_delete AFTER DELETE ON records BEGIN\n" + delta(doc_args("old", true), NONE) + remove_rows() + std::string(MIGRATION_3_APPLY) + "END;\n";

    return text;
}

}

/* ------------------------------- Schema ------------------------------- */

std::string xnote::storage::Schema::searchFill(const std::int64_t after, const std::int64_t upto)
{
    const std::string where = " WHERE r.seq > " + std::to_string(after) + " AND r.seq <= " + std::to_string(upto) + " AND r.seq NOT IN (SELECT seq FROM search_rows)";

    return "INSERT INTO search_delta (term, delta, phon) SELECT value ->> 0, sum(value ->> 1), value ->> 2 FROM records r, json_each(xn_search_diff(" + NONE + ", " + doc_args("r", false) + "))" + where + " GROUP BY value ->> 0;\n"
        + add_rows("r", "records r, ", where) + std::string(MIGRATION_3_APPLY);
}

const std::vector<std::string_view>& xnote::storage::Schema::getMigrations(void)
{
    static const std::vector<std::string_view> migrations = {
        MIGRATION_1,
        MIGRATION_2,
        migration_3(),
        MIGRATION_4,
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
