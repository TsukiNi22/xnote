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
##  @file Index.cpp

File Description:
##  Queue flush, rebuild steps, status and checks of the search index
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/Schema.hpp"
#include "xnote/search/Index.hpp"
#include "xnote/storage/Sql.hpp"
#include <sqlite3.h>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <string>
#include <chrono>

/* ------------------------------- helpers ------------------------------- */

namespace {

#define XNOTE_REBUILD_BATCH 200 // records indexed per transaction of a rebuild step

std::int64_t integer(sqlite3* db, const char* sql)
{
    xnote::storage::Statement statement(db, sql);

    return statement.step() ? statement.integer(0) : 0;
}

bool read_only(sqlite3* db)
{
    return sqlite3_db_readonly(db, "main") == 1;
}

}

/* ------------------------------- Index ------------------------------- */

std::size_t xnote::search::Index::queued(sqlite3* db) // xstyle: ignore CPP-SINGLE-STATEMENT (uses a file-local helper)
{
    return static_cast<std::size_t>(integer(db, "SELECT count(*) FROM search_queue"));
}

std::size_t xnote::search::Index::flush(sqlite3* db)
{
    std::size_t moved = 0;
    std::int64_t last = 0;

    if (read_only(db) || xnote::search::Index::queued(db) == 0) return 0;
    xnote::storage::Transaction transaction(db);
    xnote::storage::Statement read(db, "SELECT id, target, row, op, coalesce(title, ''), coalesce(alias, ''), coalesce(tags, ''), coalesce(heading, ''), coalesce(meta, ''), coalesce(body, '') FROM search_queue ORDER BY id");
    xnote::storage::Statement drop_row(db, "DELETE FROM search WHERE rowid = ?1");
    xnote::storage::Statement add_row(db, "INSERT INTO search (rowid, title, alias, tags, heading, meta, body) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)");
    xnote::storage::Statement drop_gram(db, "DELETE FROM search_grams WHERE rowid = ?1");
    xnote::storage::Statement add_gram(db, "INSERT INTO search_grams (rowid, term) VALUES (?1, ?2)");

    while (read.step()) {
        const bool grams = read.integer(1) == 1;
        const bool insert = read.integer(3) == 1;
        xnote::storage::Statement& target = grams ? (insert ? add_gram : drop_gram) : (insert ? add_row : drop_row);

        last = read.integer(0);
        target.bind(1, read.integer(2));
        if (insert && grams) target.bind(2, read.text(4));
        if (insert && !grams)
            for (int field = 0; field < XNOTE_SEARCH_FIELDS; ++field)
                target.bind(2 + field, read.text(4 + field));
        (void)target.step();
        target.reset();
        ++moved;
    }
    {
        xnote::storage::Statement clear(db, "DELETE FROM search_queue WHERE id <= ?1");

        clear.bind(1, last);
        (void)clear.step();
    }
    transaction.commit();
    return moved;
}

bool xnote::storage::IndexFill::building(sqlite3* db) // xstyle: ignore CPP-SINGLE-STATEMENT (uses a file-local helper)
{
    return integer(db, "SELECT count(*) FROM meta WHERE key = 'search_rebuild'") > 0;
}

int xnote::storage::IndexFill::rebuild(sqlite3* db, const std::chrono::milliseconds budget)
{
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

    if (!xnote::search::Index::building(db)) {
        xnote::storage::Transaction transaction(db);

        xnote::storage::sql::exec(db, "DELETE FROM search_rows; DELETE FROM search_terms; DELETE FROM search_delta; DELETE FROM search_queue;"
            "INSERT INTO search (search) VALUES ('delete-all'); INSERT INTO search_grams (search_grams) VALUES ('delete-all');"
            "INSERT INTO meta (key, value) VALUES ('search_rebuild', -1)");
        transaction.commit();
    }
    do {
        const std::int64_t after = integer(db, "SELECT value FROM meta WHERE key = 'search_rebuild'");
        std::int64_t upto = 0;

        {
            xnote::storage::Statement next(db, "SELECT seq FROM records WHERE seq > ?1 ORDER BY seq LIMIT 1 OFFSET " + std::to_string(XNOTE_REBUILD_BATCH - 1));

            next.bind(1, after);
            upto = next.step() ? next.integer(0) : INT64_MAX;
        }
        xnote::storage::Transaction transaction(db);

        xnote::storage::sql::exec(db, xnote::storage::Schema::searchFill(after, upto));
        if (upto == INT64_MAX) {
            xnote::storage::sql::exec(db, "DELETE FROM meta WHERE key = 'search_rebuild'; INSERT INTO meta (key, value) VALUES ('search', " + std::to_string(XNOTE_SEARCH_RULES) + ") ON CONFLICT (key) DO UPDATE SET value = excluded.value");
            (void)xnote::search::Index::flush(db);
            transaction.commit();
            return 100;
        }
        xnote::storage::sql::exec(db, "UPDATE meta SET value = " + std::to_string(upto) + " WHERE key = 'search_rebuild'");
        (void)xnote::search::Index::flush(db);
        transaction.commit();
    } while (std::chrono::steady_clock::now() - start < budget);
    {
        const std::int64_t after = integer(db, "SELECT value FROM meta WHERE key = 'search_rebuild'");
        const std::int64_t total = std::max<std::int64_t>(1, integer(db, "SELECT count(*) FROM records"));
        xnote::storage::Statement done(db, "SELECT count(*) FROM records WHERE seq <= ?1");

        done.bind(1, after);
        return static_cast<int>(std::min<std::int64_t>(99, (done.step() ? done.integer(0) : 0) * 100 / total));
    }
}

xnote::search::Status xnote::search::Index::status(sqlite3* db, const bool is_read_only)
{
    xnote::search::Status out;

    out.version = static_cast<int>(integer(db, "SELECT coalesce((SELECT value FROM meta WHERE key = 'search'), 0)"));
    out.rows = static_cast<std::size_t>(integer(db, "SELECT count(*) FROM search_rows"));
    out.records = static_cast<std::size_t>(integer(db, "SELECT count(DISTINCT seq) FROM search_rows"));
    out.terms = static_cast<std::size_t>(integer(db, "SELECT count(*) FROM search_terms"));
    if (xnote::search::Index::building(db)) {
        xnote::storage::Statement left(db, "SELECT count(*) FROM records WHERE seq > (SELECT value FROM meta WHERE key = 'search_rebuild') AND deleted = 0");
        const std::int64_t total = integer(db, "SELECT count(*) FROM records WHERE deleted = 0");

        out.state = "building";
        out.pending = left.step() ? static_cast<std::size_t>(left.integer(0)) : 0;
        out.progress = total > 0 ? static_cast<int>(std::min<std::int64_t>(99, (total - static_cast<std::int64_t>(out.pending)) * 100 / total)) : 0;
    } else if (out.version < XNOTE_SEARCH_RULES) out.state = "stale";
    else if (is_read_only && xnote::search::Index::queued(db) > 0) {
        out.state = "stale";
        out.pending = xnote::search::Index::queued(db);
    }
    return out;
}

bool xnote::search::Index::check(sqlite3* db)
{
    for (const char* sql: {"INSERT INTO search (search, rank) VALUES ('integrity-check', 0)", "INSERT INTO search_grams (search_grams, rank) VALUES ('integrity-check', 0)"}) {
        const int rc = sqlite3_exec(db, sql, nullptr, nullptr, nullptr);

        if (rc != SQLITE_OK) return false;
    }
    return true;
}

void xnote::search::Index::optimize(sqlite3* db)
{
    if (integer(db, "SELECT count(*) FROM sqlite_schema WHERE name = 'search'") == 0) return;
    (void)xnote::search::Index::flush(db);
    xnote::storage::sql::exec(db, "INSERT INTO search (search) VALUES ('optimize'); INSERT INTO search_grams (search_grams) VALUES ('optimize')");
}
