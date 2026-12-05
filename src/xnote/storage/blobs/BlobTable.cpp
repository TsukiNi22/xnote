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
##  @file BlobTable.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobTable.hpp"
#include "xnote/storage/blobs/Sniff.hpp"
#include "xnote/storage/Sql.hpp"
#include <string_view>
#include <optional>
#include <cstdint>
#include <string>
#include <vector>
#include <set>

namespace {

std::string hex(const std::string_view raw)
{
    constexpr std::string_view digits = "0123456789abcdef";
    std::string out;

    for (const char c: raw) {
        out += digits[(static_cast<unsigned char>(c) >> 4) & 0x0F];
        out += digits[static_cast<unsigned char>(c) & 0x0F];
    }
    return out;
}

xnote::storage::blobs::Blob row(const xnote::storage::Statement& statement)
{
    xnote::storage::blobs::Blob blob;

    blob.id = statement.text(0);
    blob.size = static_cast<std::uint64_t>(statement.integer(1));
    blob.mime = statement.text(2);
    blob.type = xnote::storage::blobs::Sniff::typeOf(blob.mime).value_or(xnote::storage::blobs::BlobType::Image);
    blob.created = statement.integer(3);
    return blob;
}

constexpr std::string_view COLUMNS = "id, size, mime, created";

// a `media` record, live or not, or one of its revisions, holds this id
constexpr std::string_view RECORD_USES = "EXISTS (SELECT 1 FROM records WHERE kind = 'media' AND (json_extract(data, '$.blob') = b.id OR json_extract(data, '$.poster') = b.id))";
constexpr std::string_view REVISION_USES = "EXISTS (SELECT 1 FROM revisions r JOIN records c ON c.seq = r.seq WHERE c.kind = 'media' AND (json_extract(r.data, '$.blob') = b.id OR json_extract(r.data, '$.poster') = b.id))";

}

void xnote::storage::blobs::BlobTable::insert(const xnote::storage::blobs::Draft& draft, const std::int64_t created)
{
    if (this->_base.isReadOnly()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageReadOnly, "the base is open read-only");
    xnote::storage::Statement statement(this->_base.getHandle(), "INSERT INTO blobs (id, size, mime, hash, created) VALUES (?1, ?2, ?3, ?4, ?5)");

    statement.bind(1, draft.blob.id);
    statement.bind(2, static_cast<std::int64_t>(draft.blob.size));
    statement.bind(3, draft.blob.mime);
    statement.bind(4, hex(draft.hash));
    statement.bind(5, created);
    (void)statement.step();
}

std::optional<xnote::storage::blobs::Blob> xnote::storage::blobs::BlobTable::find(const std::string_view id) const
{
    xnote::storage::Statement statement(this->_base.getHandle(), "SELECT " + std::string(COLUMNS) + " FROM blobs WHERE id = ?1");

    statement.bind(1, id);
    if (!statement.step()) return std::nullopt;
    return row(statement);
}

std::optional<xnote::storage::blobs::Blob> xnote::storage::blobs::BlobTable::findByHash(const std::string_view hash) const
{
    xnote::storage::Statement statement(this->_base.getHandle(), "SELECT " + std::string(COLUMNS) + " FROM blobs WHERE hash = ?1");

    statement.bind(1, hex(hash));
    if (!statement.step()) return std::nullopt;
    return row(statement);
}

bool xnote::storage::blobs::BlobTable::remove(const std::string_view id)
{
    if (this->_base.isReadOnly()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageReadOnly, "the base is open read-only");
    if (!this->find(id).has_value()) return false;
    xnote::storage::Statement statement(this->_base.getHandle(), "DELETE FROM blobs WHERE id = ?1");

    statement.bind(1, id);
    (void)statement.step();
    return true;
}

std::set<std::string> xnote::storage::blobs::BlobTable::ids(void) const
{
    xnote::storage::Statement statement(this->_base.getHandle(), "SELECT id FROM blobs");
    std::set<std::string> out;

    while (statement.step()) out.insert(statement.text(0));
    return out;
}

std::optional<xnote::storage::Ref> xnote::storage::blobs::BlobTable::liveUser(const std::string_view id) const
{
    xnote::storage::Statement statement(this->_base.getHandle(), "SELECT kind, id FROM records WHERE kind = 'media' AND deleted = 0 AND (json_extract(data, '$.blob') = ?1 OR json_extract(data, '$.poster') = ?1) LIMIT 1");

    statement.bind(1, id);
    if (!statement.step()) return std::nullopt;
    return xnote::storage::Ref{statement.text(0), statement.text(1)};
}

xnote::storage::blobs::Usage xnote::storage::blobs::BlobTable::usage(void) const
{
    xnote::storage::blobs::Usage out;
    xnote::storage::Statement count(this->_base.getHandle(), "SELECT count(*), coalesce(sum(size), 0) FROM blobs");
    xnote::storage::Statement meta(this->_base.getHandle(), "SELECT value FROM meta WHERE key = 'duress'");

    if (count.step()) {
        out.count = static_cast<std::size_t>(count.integer(0));
        out.bytes = static_cast<std::uint64_t>(count.integer(1));
    }
    if (meta.step()) {
        const std::string value = meta.text(0);

        out.duress = value == "decoy" || value == "wipe";
    }
    return out;
}

std::vector<xnote::storage::blobs::Blob> xnote::storage::blobs::BlobTable::unused(const std::int64_t before) const
{
    xnote::storage::Statement statement(this->_base.getHandle(), "SELECT b." + std::string("id, b.size, b.mime, b.created") + " FROM blobs b WHERE b.created < ?1 AND NOT " + std::string(RECORD_USES) + " AND NOT " + std::string(REVISION_USES));
    std::vector<xnote::storage::blobs::Blob> out;

    statement.bind(1, before);
    while (statement.step()) out.push_back(row(statement));
    return out;
}
