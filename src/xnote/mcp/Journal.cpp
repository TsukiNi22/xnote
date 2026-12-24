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
##  @file Journal.cpp

File Description:
##  MCP call log and inbox of proposals on the tables of migration 4
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/mcp/Journal.hpp"
#include "xnote/storage/Sql.hpp"
#include <yyjson.h>
#include <cstdint>
#include <cstdlib>
#include <memory>

namespace {

constexpr std::int64_t LOG_KEPT = 1000;
constexpr std::int64_t PENDING_MAX = 200;
constexpr const char* COLUMNS = "SELECT id, date, author, kind, page, title, rev, before, after, tags, status FROM inbox";

std::string join(const std::vector<std::string>& tags)
{
    std::string out;

    for (const std::string& tag: tags)
        out += (out.empty() ? "" : "\n") + tag;
    return out;
}

std::vector<std::string> split(const std::string& text)
{
    std::vector<std::string> out;
    std::size_t from = 0;

    while (from < text.size()) {
        const std::size_t to = std::min(text.find('\n', from), text.size());

        out.push_back(text.substr(from, to - from));
        from = to + 1;
    }
    return out;
}

xnote::mcp::Proposal proposal_of(const xnote::storage::Statement& row)
{
    xnote::mcp::Proposal out;

    out.id = row.integer(0);
    out.date = row.integer(1);
    out.author = row.text(2);
    out.kind = row.text(3);
    out.page = row.text(4);
    out.title = row.text(5);
    out.rev = static_cast<std::uint64_t>(row.integer(6));
    out.before = row.text(7);
    out.after = row.text(8);
    out.tags = split(row.text(9));
    out.status = row.text(10);
    return out;
}

}

void xnote::mcp::Journal::log(sqlite3* db, const xnote::mcp::Call& call)
{
    xnote::storage::Statement add(db, "INSERT INTO mcp_log (date, tool, args, mode, result, note) VALUES (?1, ?2, ?3, ?4, ?5, ?6)");
    xnote::storage::Statement trim(db, "DELETE FROM mcp_log WHERE id <= (SELECT max(id) FROM mcp_log) - ?1");

    add.bind(1, call.date);
    add.bind(2, call.tool);
    add.bind(3, call.args);
    add.bind(4, call.mode);
    add.bind(5, call.result);
    add.bind(6, call.note);
    (void)add.step();
    trim.bind(1, LOG_KEPT);
    (void)trim.step();
}

std::vector<xnote::mcp::Call> xnote::mcp::Journal::calls(sqlite3* db, const std::size_t limit)
{
    xnote::storage::Statement read(db, "SELECT id, date, tool, args, mode, result, note FROM mcp_log ORDER BY id DESC LIMIT ?1");
    std::vector<xnote::mcp::Call> out;

    read.bind(1, static_cast<std::int64_t>(limit));
    while (read.step())
        out.push_back({read.integer(0), read.integer(1), read.text(2), read.text(3), read.text(4), read.text(5), read.text(6)});
    return out;
}

std::int64_t xnote::mcp::Journal::add(sqlite3* db, const xnote::mcp::Proposal& proposal)
{
    xnote::storage::Statement count(db, "SELECT count(*) FROM inbox WHERE status = 'pending'");
    xnote::storage::Statement insert(db, "INSERT INTO inbox (date, author, kind, page, title, rev, before, after, tags) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9) RETURNING id");

    if (count.step() && count.integer(0) >= PENDING_MAX)
        throw utils::exception::ErrorException(utils::exception::ExternalCode::McpInboxFull);
    insert.bind(1, proposal.date);
    insert.bind(2, proposal.author);
    insert.bind(3, proposal.kind);
    insert.bind(4, proposal.page);
    insert.bind(5, proposal.title);
    insert.bind(6, static_cast<std::int64_t>(proposal.rev));
    insert.bind(7, proposal.before);
    insert.bind(8, proposal.after);
    insert.bind(9, join(proposal.tags));
    (void)insert.step();

    const std::int64_t id = insert.integer(0);

    (void)insert.step(); // RETURNING: the statement ends before its commit
    return id;
}

std::vector<xnote::mcp::Proposal> xnote::mcp::Journal::proposals(sqlite3* db)
{
    xnote::storage::Statement read(db, std::string(COLUMNS) + " ORDER BY status != 'pending', id DESC LIMIT 400");
    std::vector<xnote::mcp::Proposal> out;

    while (read.step())
        out.push_back(proposal_of(read));
    return out;
}

std::optional<xnote::mcp::Proposal> xnote::mcp::Journal::get(sqlite3* db, const std::int64_t id)
{
    xnote::storage::Statement read(db, std::string(COLUMNS) + " WHERE id = ?1");

    read.bind(1, id);
    if (!read.step()) return std::nullopt;
    return proposal_of(read);
}

void xnote::mcp::Journal::resolve(sqlite3* db, const std::int64_t id, const std::string& status, const std::string& after)
{
    xnote::storage::Statement update(db, "UPDATE inbox SET status = ?2, after = ?3 WHERE id = ?1 AND status = 'pending'");

    update.bind(1, id);
    update.bind(2, status);
    update.bind(3, after);
    (void)update.step();
}
