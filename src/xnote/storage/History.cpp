/**************************************************************\
 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝
Edition:
##  @date 05/12/2026 by @author Tsukini
File Name:
##  @file History.cpp
File Description:
##  History reads and the purge of a base
\**************************************************************/
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/History.hpp"
#include "xnote/storage/Sql.hpp"
#include <system_error>
#include <filesystem>
#include <functional>
#include <sqlite3.h>
#include <optional>
#include <utility>
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

/* ------------------------------- helpers ------------------------------- */

namespace {

sqlite3* readable(const xnote::storage::Base& base)
{
    if (!base.isOpen()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseClosed);
    return base.getHandle();
}

sqlite3* writable(const xnote::storage::Base& base)
{
    sqlite3* db = readable(base);

    if (base.isReadOnly()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageReadOnly);
    return db;
}

// The revisions a purge may remove, as a WHERE over `revisions v JOIN records r`: ?1 = before (ms) or keep, ?2 = a batch, ?3.. = the kinds
std::string revision_condition(const xnote::storage::PurgeSpec& spec)
{
    std::string sql = "v.rev <> r.rev AND NOT (r.deleted = 1 AND v.rev = (SELECT MAX(w.rev) FROM revisions w WHERE w.seq = v.seq AND w.op <> " + std::to_string(static_cast<int>(xnote::storage::Op::Delete)) + "))";

    if (spec.keep > 0) sql += " AND v.rev NOT IN (SELECT k.rev FROM revisions k WHERE k.seq = v.seq ORDER BY k.rev DESC LIMIT ?1)";
    else sql += " AND v.date < ?1";
    sql += " AND ?2 >= 0"; // every statement binds the batch
    if (!spec.kinds.empty()) {
        sql += " AND r.kind IN (";
        for (std::size_t i = 0; i < spec.kinds.size(); ++i)
            sql += std::string(i == 0 ? "" : ",") + "?" + std::to_string(i + 3);
        sql += ")";
    }
    return sql;
}

// The deleted records a purge erases (same parameters)
std::string trash_condition(const xnote::storage::PurgeSpec& spec)
{
    std::string sql = "r.deleted = 1";

    if (spec.keep == 0) sql += " AND r.updated < ?1";
    else sql += " AND ?1 > 0";
    sql += " AND ?2 >= 0";
    if (!spec.kinds.empty()) {
        sql += " AND r.kind IN (";
        for (std::size_t i = 0; i < spec.kinds.size(); ++i)
            sql += std::string(i == 0 ? "" : ",") + "?" + std::to_string(i + 3);
        sql += ")";
    }
    return sql;
}

void bind_spec(xnote::storage::Statement& statement, const xnote::storage::PurgeSpec& spec, const std::size_t batch)
{
    statement.bind(1, spec.keep > 0 ? static_cast<std::int64_t>(spec.keep) : spec.before);
    statement.bind(2, static_cast<std::int64_t>(batch));
    for (std::size_t i = 0; i < spec.kinds.size(); ++i)
        statement.bind(static_cast<int>(i + 3), spec.kinds[i]);
}

xnote::storage::Revision revision_of(xnote::storage::Statement& statement, const std::string& kind, const std::string& id)
{
    xnote::storage::Revision revision;

    revision.kind = kind;
    revision.id = id;
    revision.rev = static_cast<std::uint64_t>(statement.integer(0));
    revision.author.name = statement.text(1);
    revision.author.ai = statement.integer(2) != 0;
    revision.date = statement.integer(3);
    revision.op = static_cast<xnote::storage::Op>(statement.integer(4));
    revision.data = statement.text(5);
    return revision;
}

}

/* ------------------------------- reads ------------------------------- */

std::vector<xnote::storage::Edge> xnote::storage::History::listEdges(void) const
{
    xnote::storage::Statement statement(readable(this->_base), "SELECT from_kind, from_id, kind, to_kind, to_id FROM edges ORDER BY from_kind, from_id, kind, to_kind, to_id");
    std::vector<xnote::storage::Edge> edges;

    while (statement.step()) {
        xnote::storage::Edge edge;

        edge.from = {statement.text(0), statement.text(1)};
        edge.kind = statement.text(2);
        edge.to = {statement.text(3), statement.text(4)};
        edges.push_back(std::move(edge));
    }
    return edges;
}

std::optional<xnote::storage::Revision> xnote::storage::History::getRevision(const std::string& kind, const std::string& id, const std::uint64_t rev) const
{
    sqlite3* db = readable(this->_base);
    xnote::storage::Statement record(db, "SELECT seq FROM records WHERE kind = ?1 AND id = ?2");
    xnote::storage::Statement statement(db, "SELECT rev, author, ai, date, op, data FROM revisions WHERE seq = ?1 AND rev = ?2");

    record.bind(1, kind);
    record.bind(2, id);
    if (!record.step()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound);
    statement.bind(1, record.integer(0));
    statement.bind(2, static_cast<std::int64_t>(rev));
    if (!statement.step()) return std::nullopt;
    return revision_of(statement, kind, id);
}

std::vector<xnote::storage::Trashed> xnote::storage::History::listDeleted(const std::string& kind) const
{
    xnote::storage::Statement statement(readable(this->_base), "SELECT r.kind, r.id, r.rev, r.updated, r.data, COALESCE(v.author, ''), COALESCE(v.ai, 0) FROM records r LEFT JOIN revisions v ON v.seq = r.seq AND v.rev = r.rev WHERE r.deleted = 1 AND (?1 = '' OR r.kind = ?1) ORDER BY r.updated DESC, r.seq DESC");
    std::vector<xnote::storage::Trashed> out;

    statement.bind(1, kind);
    while (statement.step()) {
        xnote::storage::Trashed item;

        item.kind = statement.text(0);
        item.id = statement.text(1);
        item.rev = static_cast<std::uint64_t>(statement.integer(2));
        item.date = statement.integer(3);
        item.data = statement.text(4);
        item.author.name = statement.text(5);
        item.author.ai = statement.integer(6) != 0;
        out.push_back(std::move(item));
    }
    return out;
}

xnote::storage::PurgeCount xnote::storage::History::purgePlan(const xnote::storage::PurgeSpec& spec) const
{
    sqlite3* db = readable(this->_base);
    xnote::storage::PurgeCount count;
    xnote::storage::Statement revisions(db, "SELECT COUNT(*) FROM revisions v JOIN records r ON r.seq = v.seq WHERE " + revision_condition(spec));

    bind_spec(revisions, spec, 0);
    if (revisions.step()) count.revisions = static_cast<std::uint64_t>(revisions.integer(0));
    if (spec.trash) {
        xnote::storage::Statement records(db, "SELECT COUNT(*) FROM records r WHERE " + trash_condition(spec));

        bind_spec(records, spec, 0);
        if (records.step()) count.records = static_cast<std::uint64_t>(records.integer(0));
    }
    return count;
}

std::uint64_t xnote::storage::History::fileSize(void) const
{
    const std::function<std::uint64_t(const std::filesystem::path&)> sizeOf = [](const std::filesystem::path& path) {
        std::error_code error;
        const std::uintmax_t size = std::filesystem::file_size(path, error);

        return error ? std::uint64_t(0) : static_cast<std::uint64_t>(size);
    };

    // base.xnote and, for an Open base, the WAL that still holds its latest pages
    return sizeOf(this->_base.getFolder() / "base.xnote") + sizeOf(this->_base.getFolder() / "base.xnote-wal");
}

bool xnote::storage::History::hasBackup(void) const
{
    std::error_code error;

    return std::filesystem::exists(this->_base.getFolder() / "base.prev", error);
}

/* ------------------------------- writes ------------------------------- */

std::size_t xnote::storage::History::purgeRevisions(const xnote::storage::PurgeSpec& spec, const std::size_t batch)
{
    sqlite3* db = writable(this->_base);
    xnote::storage::Transaction transaction(db);
    xnote::storage::Statement statement(db, "DELETE FROM revisions WHERE (seq, rev) IN (SELECT v.seq, v.rev FROM revisions v JOIN records r ON r.seq = v.seq WHERE " + revision_condition(spec) + " LIMIT ?2)");

    bind_spec(statement, spec, batch);
    (void)statement.step();
    const std::size_t count = static_cast<std::size_t>(sqlite3_changes64(db));

    transaction.commit();
    return count;
}

std::size_t xnote::storage::History::purgeTrash(const xnote::storage::PurgeSpec& spec, const std::size_t batch)
{
    sqlite3* db = writable(this->_base);
    xnote::storage::Transaction transaction(db);
    xnote::storage::Statement pick(db, "SELECT r.seq, r.kind, r.id FROM records r WHERE " + trash_condition(spec) + " LIMIT ?2");
    xnote::storage::Statement edges(db, "DELETE FROM edges WHERE from_kind = ?1 AND from_id = ?2");
    xnote::storage::Statement revisions(db, "DELETE FROM revisions WHERE seq = ?1");
    xnote::storage::Statement record(db, "DELETE FROM records WHERE seq = ?1");
    std::vector<std::int64_t> seqs;
    std::vector<std::pair<std::string, std::string>> ends;

    bind_spec(pick, spec, batch);
    while (pick.step()) {
        seqs.push_back(pick.integer(0));
        ends.emplace_back(pick.text(1), pick.text(2));
    }
    for (std::size_t i = 0; i < seqs.size(); ++i) {
        edges.reset();
        edges.bind(1, ends[i].first);
        edges.bind(2, ends[i].second);
        (void)edges.step();
        revisions.reset();
        revisions.bind(1, seqs[i]);
        (void)revisions.step();
        record.reset();
        record.bind(1, seqs[i]);
        (void)record.step();
    }
    transaction.commit();
    return seqs.size();
}

void xnote::storage::History::compact(void)
{
    sqlite3* db = writable(this->_base);

    // The FTS5 tables of the search index (migration 3) merge their segments first, so the VACUUM gives their space back
    xnote::storage::sql::exec(db, "INSERT INTO search (search) VALUES ('optimize'); INSERT INTO search_grams (search_grams) VALUES ('optimize')");
    xnote::storage::sql::exec(db, "VACUUM");
    if (this->_base.getKind() == xnote::storage::BaseKind::Open) xnote::storage::sql::exec(db, "PRAGMA wal_checkpoint(TRUNCATE)");
}

bool xnote::storage::History::removeBackup(void)
{
    std::error_code error;

    (void)writable(this->_base);
    return std::filesystem::remove(this->_base.getFolder() / "base.prev", error) && !error;
}
