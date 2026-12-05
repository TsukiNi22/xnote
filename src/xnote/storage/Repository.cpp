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
##  @file Repository.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/storage/Sql.hpp"
#include <string_view>
#include <algorithm>
#include <functional>
#include <sqlite3.h>
#include <optional>
#include <yyjson.h>
#include <cstdint>
#include <cstddef>
#include <random>
#include <string>
#include <vector>

#define XNOTE_MAX_RECORD (16 * 1024 * 1024) // bytes of the JSON of one record
#define XNOTE_MAX_KIND 32 // characters of a kind
#define XNOTE_MAX_ID 128 // characters of an id
#define XNOTE_MAX_CURSOR 18 // digits of a cursor (fits an int64)

/* ------------------------------- helpers ------------------------------- */

namespace {

// One row of records: seq is the creation order (the cursor of the lists and the key of the revisions)
struct Row {
    std::int64_t seq = 0;
    xnote::storage::Record record;
};

constexpr std::string_view ROW_COLUMNS = "seq, kind, id, data, rev, created, updated, deleted";

void check_kind(const std::string& kind)
{
    bool valid = !kind.empty() && kind.size() <= XNOTE_MAX_KIND;

    for (const char c: kind)
        valid = valid && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_');
    if (!valid) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageInvalidKind);
}

void check_id(const std::string& id)
{
    bool valid = !id.empty() && id.size() <= XNOTE_MAX_ID && id[0] != '.';

    for (const char c: id)
        valid = valid && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-');
    if (!valid) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageInvalidId);
}

void check_ref(const xnote::storage::Ref& ref)
{
    check_kind(ref.kind);
    check_id(ref.id);
}

// A JSON object (strict RFC 8259, valid UTF-8, 16 MiB at most); yyjson reads without recursion
void check_json(const std::string& data)
{
    yyjson_doc* doc = nullptr;
    bool object = false;

    if (data.size() > XNOTE_MAX_RECORD) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageInvalidJson, "record over 16 MiB");
    doc = yyjson_read(data.data(), data.size(), YYJSON_READ_NOFLAG);
    object = doc && yyjson_is_obj(yyjson_doc_get_root(doc));
    yyjson_doc_free(doc);
    if (!object) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageInvalidJson);
}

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

// ULID: 48 bits of time (ms) then 80 random bits, Crockford base 32 (26 characters, sorted by creation time)
std::string new_ulid(void)
{
    static constexpr std::string_view alphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
    std::uint64_t time = static_cast<std::uint64_t>(xnote::storage::sql::now());
    std::random_device device;
    std::string id(26, '0');

    for (std::size_t i = 10; i > 0; --i) {
        id[i - 1] = alphabet[time & 31];
        time >>= 5;
    }
    for (std::size_t i = 10; i < 26; ++i)
        id[i] = alphabet[device() & 31];
    return id;
}

Row row_of(const xnote::storage::Statement& statement)
{
    Row row;

    row.seq = statement.integer(0);
    row.record.kind = statement.text(1);
    row.record.id = statement.text(2);
    row.record.data = statement.text(3);
    row.record.rev = static_cast<std::uint64_t>(statement.integer(4));
    row.record.created = statement.integer(5);
    row.record.updated = statement.integer(6);
    row.record.deleted = statement.integer(7) != 0;
    return row;
}

std::optional<Row> find(sqlite3* db, const std::string& kind, const std::string& id)
{
    xnote::storage::Statement statement(db, "SELECT " + std::string(ROW_COLUMNS) + " FROM records WHERE kind = ?1 AND id = ?2");

    statement.bind(1, kind);
    statement.bind(2, id);
    if (!statement.step()) return std::nullopt;
    return row_of(statement);
}

// The live record (StorageNotFound when missing or deleted, StorageConflict when rev is not its revision)
Row find_live(sqlite3* db, const std::string& kind, const std::string& id, const std::uint64_t rev)
{
    const std::optional<Row> row = find(db, kind, id);

    if (!row || row->record.deleted) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound);
    if (row->record.rev != rev) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageConflict, "current revision " + std::to_string(row->record.rev));
    return *row;
}

// The new state of a row (data, rev, updated, deleted)
void save(sqlite3* db, const Row& row)
{
    xnote::storage::Statement statement(db, "UPDATE records SET data = ?1, rev = ?2, updated = ?3, deleted = ?4 WHERE seq = ?5");

    statement.bind(1, row.record.data);
    statement.bind(2, static_cast<std::int64_t>(row.record.rev));
    statement.bind(3, row.record.updated);
    statement.bind(4, static_cast<std::int64_t>(row.record.deleted));
    statement.bind(5, row.seq);
    (void)statement.step();
}

// The revision of a write, then the change number of the base +1 (returned)
std::uint64_t log_write(sqlite3* db, const Row& row, const xnote::storage::Op op, const xnote::storage::Author& author)
{
    xnote::storage::Statement revision(db, "INSERT INTO revisions (seq, rev, author, ai, date, op, data) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)");
    xnote::storage::Statement change(db, "UPDATE meta SET value = value + 1 WHERE key = 'change' RETURNING value");

    revision.bind(1, row.seq);
    revision.bind(2, static_cast<std::int64_t>(row.record.rev));
    revision.bind(3, author.name);
    revision.bind(4, static_cast<std::int64_t>(author.ai));
    revision.bind(5, row.record.updated);
    revision.bind(6, static_cast<std::int64_t>(op));
    revision.bind(7, op == xnote::storage::Op::Delete ? std::string_view("null") : std::string_view(row.record.data));
    (void)revision.step();
    if (!change.step()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid, "no change number");
    return static_cast<std::uint64_t>(change.integer(0));
}

std::vector<xnote::storage::Edge> edges_of(xnote::storage::Statement& statement)
{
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

}

/* ------------------------------- records ------------------------------- */

xnote::storage::Record xnote::storage::Repository::create(const std::string& kind, const std::string& data, const xnote::storage::Author& author, const std::string& id)
{
    sqlite3* db = writable(this->_base);
    std::optional<Row> current;
    std::uint64_t number = 0;
    Row row;

    check_kind(kind);
    if (!id.empty()) check_id(id);
    check_json(data);

    xnote::storage::Transaction transaction(db);

    row.record.id = id.empty() ? new_ulid() : id;
    current = find(db, kind, row.record.id);
    while (id.empty() && current) { // a ULID taken: practically never
        row.record.id = new_ulid();
        current = find(db, kind, row.record.id);
    }
    if (current && !current->record.deleted) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageConflict, "id taken");
    if (current) { // a deleted record comes back with its history
        row = *current;
        row.record.data = data;
        row.record.rev += 1;
        row.record.updated = xnote::storage::sql::now();
        row.record.deleted = false;
        save(db, row);
    } else {
        xnote::storage::Statement insert(db, "INSERT INTO records (kind, id, data, rev, created, updated) VALUES (?1, ?2, ?3, 1, ?4, ?4)");

        row.record.kind = kind;
        row.record.data = data;
        row.record.rev = 1;
        row.record.created = xnote::storage::sql::now();
        row.record.updated = row.record.created;
        insert.bind(1, kind);
        insert.bind(2, row.record.id);
        insert.bind(3, data);
        insert.bind(4, row.record.created);
        (void)insert.step();
        row.seq = static_cast<std::int64_t>(sqlite3_last_insert_rowid(db));
    }
    number = log_write(db, row, xnote::storage::Op::Create, author);
    transaction.commit();
    this->_changes.push_back({xnote::storage::Op::Create, kind, row.record.id, row.record.rev, number, author});
    return row.record;
}

std::optional<xnote::storage::Record> xnote::storage::Repository::get(const std::string& kind, const std::string& id) const
{
    sqlite3* db = readable(this->_base);
    std::optional<Row> row;

    check_kind(kind);
    check_id(id);
    row = find(db, kind, id);
    if (!row) return std::nullopt;
    return row->record;
}

std::size_t xnote::storage::Repository::count(const xnote::storage::Query& query) const
{
    sqlite3* db = readable(this->_base);
    // with the deleted ones the count is read in the (kind, id) index alone: no row to open
    xnote::storage::Statement statement(db, std::string("SELECT COUNT(*) FROM records WHERE kind = ?1 AND (?2 = '' OR (id >= ?2 AND id < ?3))") + (query.withDeleted ? "" : " AND deleted = 0"));

    check_kind(query.kind);
    statement.bind(1, query.kind);
    statement.bind(2, query.prefix);
    statement.bind(3, query.prefix + '\x7f');
    if (!statement.step()) return 0;
    return static_cast<std::size_t>(statement.integer(0));
}

void xnote::storage::Repository::batch(const std::function<void(void)>& writes, const std::string& quietKind)
{
    sqlite3* db = writable(this->_base);
    const std::size_t before = this->_changes.size();
    xnote::storage::Transaction transaction(db);

    try {
        writes(); // the writes inside see an open transaction and do not start their own
        transaction.commit();
    } catch (...) { // the transaction rolls back when it goes out of scope
        this->_changes.resize(std::min(before, this->_changes.size()));
        throw;
    }
    if (!quietKind.empty())
        this->_changes.erase(std::remove_if(this->_changes.begin() + static_cast<std::ptrdiff_t>(before), this->_changes.end(), [&quietKind](const xnote::storage::Change& change) {return change.kind == quietKind;}), this->_changes.end());
}

xnote::storage::Page xnote::storage::Repository::list(const xnote::storage::Query& query) const
{
    sqlite3* db = readable(this->_base);
    xnote::storage::Statement statement(db, "SELECT " + std::string(ROW_COLUMNS) + " FROM records WHERE kind = ?1 AND seq > ?2 AND (?3 OR deleted = 0) AND (?5 = '' OR (id >= ?5 AND id < ?6)) ORDER BY seq LIMIT ?4");
    std::int64_t after = 0;
    std::int64_t last = 0;
    xnote::storage::Page page;

    check_kind(query.kind);
    if (!query.cursor.empty()) {
        const bool digits = query.cursor.size() <= XNOTE_MAX_CURSOR && std::all_of(query.cursor.begin(), query.cursor.end(), [](const char c) {return c >= '0' && c <= '9';});

        if (!digits) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageInvalidCursor);
        after = std::stoll(query.cursor);
    }
    page.rev = this->getChangeNumber();
    statement.bind(1, query.kind);
    statement.bind(2, after);
    statement.bind(3, static_cast<std::int64_t>(query.withDeleted));
    statement.bind(4, query.limit == 0 ? std::int64_t(-1) : static_cast<std::int64_t>(query.limit) + 1); // one more: is there a next page
    statement.bind(5, query.prefix);
    statement.bind(6, query.prefix + '\x7f'); // ids are ASCII below 0x7f: the end of the prefix range
    while (statement.step()) {
        Row row = row_of(statement);

        if (query.limit != 0 && page.records.size() == query.limit) {
            page.next = std::to_string(last);
            break;
        }
        last = row.seq;
        page.records.push_back(std::move(row.record));
    }
    return page;
}

xnote::storage::Record xnote::storage::Repository::update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op)
{
    sqlite3* db = writable(this->_base);
    std::uint64_t number = 0;
    Row row;

    check_kind(kind);
    check_id(id);
    check_json(data);

    xnote::storage::Transaction transaction(db);

    if (op == xnote::storage::Op::Revert) { // a restore: the deleted record comes back
        const std::optional<Row> found = find(db, kind, id);

        if (!found) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound);
        if (found->record.rev != rev) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageConflict, "current revision " + std::to_string(found->record.rev));
        row = *found;
        row.record.deleted = false;
    } else row = find_live(db, kind, id, rev);
    row.record.data = data;
    row.record.rev += 1;
    row.record.updated = xnote::storage::sql::now();
    save(db, row);
    number = log_write(db, row, op, author);
    transaction.commit();
    this->_changes.push_back({op, kind, id, row.record.rev, number, author});
    return row.record;
}

xnote::storage::Record xnote::storage::Repository::remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author)
{
    sqlite3* db = writable(this->_base);
    std::uint64_t number = 0;
    Row row;

    check_kind(kind);
    check_id(id);

    xnote::storage::Transaction transaction(db);

    row = find_live(db, kind, id, rev);
    row.record.rev += 1;
    row.record.updated = xnote::storage::sql::now();
    row.record.deleted = true; // the data stays (trash view, revert)
    save(db, row);
    number = log_write(db, row, xnote::storage::Op::Delete, author);
    transaction.commit();
    this->_changes.push_back({xnote::storage::Op::Delete, kind, id, row.record.rev, number, author});
    return row.record;
}

/* ------------------------------- history ------------------------------- */

std::vector<xnote::storage::Revision> xnote::storage::Repository::history(const std::string& kind, const std::string& id) const
{
    sqlite3* db = readable(this->_base);
    std::vector<xnote::storage::Revision> revisions;
    std::optional<Row> row;

    check_kind(kind);
    check_id(id);
    row = find(db, kind, id);
    if (!row) return revisions;

    xnote::storage::Statement statement(db, "SELECT rev, author, ai, date, op, data FROM revisions WHERE seq = ?1 ORDER BY rev");

    statement.bind(1, row->seq);
    while (statement.step()) {
        xnote::storage::Revision revision;

        revision.kind = kind;
        revision.id = id;
        revision.rev = static_cast<std::uint64_t>(statement.integer(0));
        revision.author = {statement.text(1), statement.integer(2) != 0};
        revision.date = statement.integer(3);
        revision.op = static_cast<xnote::storage::Op>(statement.integer(4));
        revision.data = statement.text(5);
        revisions.push_back(std::move(revision));
    }
    return revisions;
}

xnote::storage::Record xnote::storage::Repository::revert(const std::string& kind, const std::string& id, const std::uint64_t to, const xnote::storage::Author& author)
{
    sqlite3* db = writable(this->_base);
    std::optional<Row> current;
    std::uint64_t number = 0;
    Row row;

    check_kind(kind);
    check_id(id);

    xnote::storage::Transaction transaction(db);
    xnote::storage::Statement statement(db, "SELECT data FROM revisions WHERE seq = ?1 AND rev = ?2 AND op != ?3");

    current = find(db, kind, id);
    if (!current) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound);
    row = *current;
    statement.bind(1, row.seq);
    statement.bind(2, static_cast<std::int64_t>(to));
    statement.bind(3, static_cast<std::int64_t>(xnote::storage::Op::Delete));
    if (!statement.step()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound, "no revision " + std::to_string(to) + " with data");
    row.record.data = statement.text(0);
    row.record.rev += 1;
    row.record.updated = xnote::storage::sql::now();
    row.record.deleted = false;
    save(db, row);
    number = log_write(db, row, xnote::storage::Op::Revert, author);
    transaction.commit();
    this->_changes.push_back({xnote::storage::Op::Revert, kind, id, row.record.rev, number, author});
    return row.record;
}

std::size_t xnote::storage::Repository::purge(const std::string& kind, const std::string& id, const std::uint64_t keep)
{
    sqlite3* db = writable(this->_base);
    std::optional<Row> row;
    std::size_t count = 0;

    check_kind(kind);
    check_id(id);

    xnote::storage::Transaction transaction(db);
    xnote::storage::Statement statement(db, "DELETE FROM revisions WHERE seq = ?1 AND rev NOT IN (SELECT rev FROM revisions WHERE seq = ?1 ORDER BY rev DESC LIMIT ?2)");

    row = find(db, kind, id);
    if (!row) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound);
    statement.bind(1, row->seq);
    statement.bind(2, static_cast<std::int64_t>(std::max<std::uint64_t>(keep, 1))); // the last revision always stays
    (void)statement.step();
    count = static_cast<std::size_t>(sqlite3_changes64(db));
    transaction.commit();
    return count;
}

/* ------------------------------- edges ------------------------------- */

void xnote::storage::Repository::setEdges(const xnote::storage::Ref& from, const std::string& kind, const std::vector<xnote::storage::Ref>& to)
{
    sqlite3* db = writable(this->_base);

    check_ref(from);
    check_kind(kind);
    for (const xnote::storage::Ref& target: to)
        check_ref(target);

    xnote::storage::Transaction transaction(db);
    xnote::storage::Statement clear(db, "DELETE FROM edges WHERE from_kind = ?1 AND from_id = ?2 AND kind = ?3");
    xnote::storage::Statement insert(db, "INSERT OR IGNORE INTO edges (from_kind, from_id, kind, to_kind, to_id) VALUES (?1, ?2, ?3, ?4, ?5)");

    clear.bind(1, from.kind);
    clear.bind(2, from.id);
    clear.bind(3, kind);
    (void)clear.step();
    insert.bind(1, from.kind);
    insert.bind(2, from.id);
    insert.bind(3, kind);
    for (const xnote::storage::Ref& target: to) {
        insert.reset();
        insert.bind(4, target.kind);
        insert.bind(5, target.id);
        (void)insert.step();
    }
    transaction.commit();
}

std::vector<xnote::storage::Edge> xnote::storage::Repository::getEdges(const xnote::storage::Ref& from) const
{
    sqlite3* db = readable(this->_base);
    xnote::storage::Statement statement(db, "SELECT from_kind, from_id, kind, to_kind, to_id FROM edges WHERE from_kind = ?1 AND from_id = ?2 ORDER BY kind, to_kind, to_id");

    check_ref(from);
    statement.bind(1, from.kind);
    statement.bind(2, from.id);
    return edges_of(statement);
}

std::vector<xnote::storage::Edge> xnote::storage::Repository::getBacklinks(const xnote::storage::Ref& to) const
{
    sqlite3* db = readable(this->_base);
    xnote::storage::Statement statement(db, "SELECT from_kind, from_id, kind, to_kind, to_id FROM edges WHERE to_kind = ?1 AND to_id = ?2 ORDER BY from_kind, from_id, kind");

    check_ref(to);
    statement.bind(1, to.kind);
    statement.bind(2, to.id);
    return edges_of(statement);
}

/* ------------------------------- changes ------------------------------- */

std::uint64_t xnote::storage::Repository::getChangeNumber(void) const
{
    xnote::storage::Statement statement(readable(this->_base), "SELECT value FROM meta WHERE key = 'change'");

    if (!statement.step()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid, "no change number");
    return static_cast<std::uint64_t>(statement.integer(0));
}

std::vector<xnote::storage::Change> xnote::storage::Repository::takeChanges(void)
{
    std::vector<xnote::storage::Change> changes;

    changes.swap(this->_changes);
    return changes;
}
