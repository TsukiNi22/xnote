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
##  @file RecordRoutes.cpp

File Description:
##  Generic record routes: list, create, read, replace, merge patch, delete (the revision travels in If-Match)
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobService.hpp"
#include "xnote/api/routes/VaultRoutes.hpp"
#include "xnote/notebook/content/Media.hpp"
#include "xnote/profiler/record/Record.hpp"
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/blobs/Sniff.hpp"
#include "xnote/profiler/date/Date.hpp"
#include "xnote/vault/entry/Entry.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/api/IRecordStore.hpp"
#include "xnote/api/wire/Errors.hpp"
#include "xnote/api/wire/Json.hpp"
#include "xnote/api/wire/Wire.hpp"
#include "xnote/api/Api.hpp"
#include <functional>
#include <optional>
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

#define XNOTE_LIST_DEFAULT 100 // records of a page without ?limit=
#define XNOTE_LIST_MAX 1000 // records of a page at most
#define XNOTE_FIELDS_MAX 64 // names in ?fields=
#define XNOTE_AUTHOR_MAX 128 // bytes of an author name
#define XNOTE_ID_MAX 128 // bytes of a record id

/* ------------------------------- helpers ------------------------------- */

namespace {

// kind: 1 to 32 of a-z 0-9 _ (the rule of the storage)
void check_kind(const std::string& kind)
{
    bool valid = !kind.empty() && kind.size() <= 32;

    for (const char c: kind)
        valid = valid && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_');
    if (!valid || kind == "graph" || kind == "trash" || kind == "purge" || kind == "settings" || kind == "search" || kind == "complete" || kind == "palette" || kind == "network") throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageInvalidKind); // routes of /b/{b}/ (graph, trash, purge, content settings, search, completion, palette)
}

// id: a ULID, or the natural key of a kind (ex: the date of a journal entry, 2026-12-04): 1 to 128 of A-Z a-z 0-9 . _ -, not starting with a dot
void check_id(const std::string& id)
{
    bool valid = !id.empty() && id.size() <= XNOTE_ID_MAX && id.front() != '.';

    for (const char c: id)
        valid = valid && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-');
    if (!valid) xnote::api::Wire::badRequest("invalid record id");
}

// cursor: opaque for the client, short and printable (the storage checks what it means)
void check_cursor(const std::string& cursor)
{
    bool valid = cursor.size() <= 256;

    for (const char c: cursor)
        valid = valid && c >= 0x21 && c < 0x7F;
    if (!valid) xnote::api::Wire::badRequest("invalid cursor");
}

std::string query_of(const xnote::server::Request& request, const std::string& key)
{
    const auto it = request.query.find(key);

    return it == request.query.end() ? std::string() : it->second;
}

// If-Match: the revision read, bare or quoted
std::uint64_t if_match(const xnote::server::Request& request)
{
    const auto it = request.headers.find("if-match");
    std::string text;

    if (it == request.headers.end()) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiPreconditionRequired);
    text = it->second;
    if (text.size() >= 2 && text.front() == '"' && text.back() == '"') text = text.substr(1, text.size() - 2);
    return xnote::api::Wire::number(text, "If-Match");
}

xnote::storage::Author author_of(const xnote::server::Request& request, const xnote::api::Json* body)
{
    xnote::storage::Author author;
    std::optional<std::string> name;

    if (body != nullptr && body->has("author")) {
        name = body->getString("author");
        if (!name) xnote::api::Wire::badRequest("author must be a string");
    } else if (request.query.contains("author")) name = request.query.at("author"); // DELETE carries no body
    if (name && !name->empty()) {
        if (name->size() > XNOTE_AUTHOR_MAX) xnote::api::Wire::badRequest("author is too long");
        author.name = *name;
    }
    author.ai = request.ai; // the UI is never an AI: only the MCP tools set the flag
    return author;
}

// The data to store by the rules of the base mode; previous is empty for a new record
std::string stored_data(const std::string_view mode, const std::string_view kind, const std::string_view previous, const std::string& incoming, const xnote::storage::Author& author)
{
    if (xnote::profiler::record::applies(mode, kind)) return xnote::profiler::record::stored(kind, previous, incoming, author.name, xnote::profiler::date::today());
    return xnote::api::VaultRoutes::stored(mode, kind, previous, incoming);
}

bool keeps_previous(const std::string_view mode, const std::string_view kind)
{
    return xnote::vault::entry::applies(mode, kind) || xnote::profiler::record::applies(mode, kind);
}

std::vector<std::string> fields_of(const xnote::server::Request& request)
{
    const std::string text = query_of(request, "fields");
    std::vector<std::string> fields;
    std::size_t from = 0;

    while (from < text.size()) {
        std::size_t to = text.find(',', from);

        if (to == std::string::npos) to = text.size();
        if (to > from) fields.push_back(text.substr(from, to - from));
        from = to + 1;
    }
    if (fields.size() > XNOTE_FIELDS_MAX) xnote::api::Wire::badRequest("too many fields");
    return fields;
}

// A `media` record names blobs of the base: they must exist, the type must fit (the shape is the validator of notebook/Media)
void check_media(xnote::storage::blobs::BlobService* blobs, const std::string& kind, const std::string& data)
{
    const std::function<bool(const xnote::storage::blobs::Blob&)> av = [](const xnote::storage::blobs::Blob& blob) {return blob.type == xnote::storage::blobs::BlobType::Video || blob.type == xnote::storage::blobs::BlobType::Audio;};

    if (kind != "media" || blobs == nullptr) return;
    const std::optional<std::string> id = xnote::notebook::Media::blobOf(data);
    const std::optional<std::string> poster = xnote::notebook::Media::posterOf(data);
    const std::optional<std::string> type = xnote::api::Json::parse(data).getString("type");

    if (id.has_value() && type.has_value()) {
        const xnote::storage::blobs::Blob blob = blobs->info(*id); // StorageBlobNotFound
        const std::string_view name = xnote::storage::blobs::Sniff::typeName(blob.type);
        const bool container = blob.mime.ends_with("/mp4") || blob.mime.ends_with("/webm") || blob.mime.ends_with("/ogg");

        if (*type != name && !(av(blob) && container && (*type == "video" || *type == "audio")))
            throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookInvalid, "type: the blob is " + std::string(name) + ", not " + *type);
    }
    if (poster.has_value() && blobs->info(*poster).type != xnote::storage::blobs::BlobType::Image)
        throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookInvalid, "poster: must be an image blob");
}

xnote::server::Response record_response(const int status, const xnote::storage::Record& record)
{
    xnote::server::Response response;

    response.status = status;
    response.body = xnote::api::Json::data(xnote::api::Wire::record(record), record.rev);
    return response;
}

// The record of this kind that is not deleted, else StorageNotFound
xnote::storage::Record fetch(const xnote::api::IRecordStore& store, const std::string& kind, const std::string& id)
{
    const std::optional<xnote::storage::Record> record = store.get(kind, id);

    if (!record || record->deleted) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound);
    return *record;
}

// 409 with the current revision, so the client can reload
xnote::server::Response conflict(const xnote::api::IRecordStore& store, const std::string& kind, const std::string& id, const utils::exception::IException& e)
{
    xnote::api::Failure failure = xnote::api::Errors::describe(e);
    const std::optional<xnote::storage::Record> current = store.get(kind, id);

    if (current) failure.info = "{\"rev\":" + std::to_string(current->rev) + "}";
    return xnote::api::Errors::response(failure);
}

bool is_conflict(const utils::exception::IException& e)
{
    return e.getCode() == static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::StorageConflict);
}

// The JSON body: an object with an object member "data"
xnote::api::Json read_body(const xnote::server::Request& request)
{
    xnote::api::Json body = xnote::api::Json::parse(request.body);

    if (!body.isObject()) xnote::api::Wire::badRequest("the body must be a JSON object");
    if (!body.isObject("data")) xnote::api::Wire::badRequest("data is required");
    return body;
}

} // namespace

/* ------------------------------- routes ------------------------------- */

xnote::server::Response xnote::api::Api::listRecords_(const xnote::server::Request& request) const
{
    const xnote::api::Api::Entry entry = this->resolve_(request, false);
    const std::string limitText = query_of(request, "limit");
    std::size_t limit = limitText.empty() ? XNOTE_LIST_DEFAULT : static_cast<std::size_t>(xnote::api::Wire::number(limitText, "limit"));
    xnote::storage::Query query;
    xnote::server::Response response;

    query.kind = request.params.at("kind");
    check_kind(query.kind);
    query.cursor = query_of(request, "cursor");
    check_cursor(query.cursor);
    if (limit == 0 || limit > XNOTE_LIST_MAX) limit = XNOTE_LIST_MAX;
    query.limit = limit;
    xnote::storage::Page page = entry.store->list(query);

    for (xnote::storage::Record& record: page.records)
        record = xnote::api::VaultRoutes::shown(entry.info.mode, std::move(record));
    response.body = xnote::api::Wire::list(page, fields_of(request));
    return response;
}

xnote::server::Response xnote::api::Api::createRecord_(const xnote::server::Request& request) const
{
    const xnote::api::Api::Entry entry = this->resolve_(request, true);
    const std::string kind = request.params.at("kind");
    const xnote::api::Json body = read_body(request);
    std::string id;

    check_kind(kind);
    if (body.has("id")) {
        const std::optional<std::string> proposed = body.getString("id");

        if (!proposed) xnote::api::Wire::badRequest("id must be a string");
        id = *proposed;
        check_id(id);
    }
    check_media(entry.blobs, kind, *body.getRaw("data"));
    return record_response(201, xnote::api::VaultRoutes::shown(entry.info.mode, entry.store->create(kind, id, stored_data(entry.info.mode, kind, {}, *body.getRaw("data"), author_of(request, &body)), author_of(request, &body))));
}

xnote::server::Response xnote::api::Api::getRecord_(const xnote::server::Request& request) const
{
    const xnote::api::Api::Entry entry = this->resolve_(request, false);
    const std::string kind = request.params.at("kind");
    const std::string id = request.params.at("id");

    check_kind(kind);
    check_id(id);
    return record_response(200, xnote::api::VaultRoutes::shown(entry.info.mode, fetch(*entry.store, kind, id)));
}

xnote::server::Response xnote::api::Api::replaceRecord_(const xnote::server::Request& request) const
{
    const xnote::api::Api::Entry entry = this->resolve_(request, true);
    const std::string kind = request.params.at("kind");
    const std::string id = request.params.at("id");
    std::uint64_t rev = 0;

    check_kind(kind);
    check_id(id);
    rev = if_match(request);
    const xnote::api::Json body = read_body(request);

    (void)fetch(*entry.store, kind, id);
    check_media(entry.blobs, kind, *body.getRaw("data"));
    try {
        const std::string data = keeps_previous(entry.info.mode, kind) ? stored_data(entry.info.mode, kind, fetch(*entry.store, kind, id).data, *body.getRaw("data"), author_of(request, &body)) : *body.getRaw("data");

        return record_response(200, xnote::api::VaultRoutes::shown(entry.info.mode, entry.store->update(kind, id, data, rev, author_of(request, &body))));
    } catch (const utils::exception::IException& e) {
        if (is_conflict(e)) return conflict(*entry.store, kind, id, e);
        throw;
    }
}

xnote::server::Response xnote::api::Api::patchRecord_(const xnote::server::Request& request) const
{
    const xnote::api::Api::Entry entry = this->resolve_(request, true);
    const std::string kind = request.params.at("kind");
    const std::string id = request.params.at("id");
    std::uint64_t rev = 0;

    check_kind(kind);
    check_id(id);
    rev = if_match(request);
    const xnote::api::Json body = read_body(request);
    const xnote::storage::Record current = fetch(*entry.store, kind, id);

    try {
        if (current.rev != rev) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageConflict);
        const std::string merged = xnote::api::Json::mergePatch(current.data, *body.getRaw("data"));

        check_media(entry.blobs, kind, merged);
        const std::string data = stored_data(entry.info.mode, kind, current.data, merged, author_of(request, &body));

        return record_response(200, xnote::api::VaultRoutes::shown(entry.info.mode, entry.store->update(kind, id, data, rev, author_of(request, &body)))); // the rev check of update covers a write between the read and here
    } catch (const utils::exception::IException& e) {
        if (is_conflict(e)) return conflict(*entry.store, kind, id, e);
        throw;
    }
}

xnote::server::Response xnote::api::Api::deleteRecord_(const xnote::server::Request& request) const
{
    const xnote::api::Api::Entry entry = this->resolve_(request, true);
    const std::string kind = request.params.at("kind");
    const std::string id = request.params.at("id");
    xnote::server::Response response;
    std::uint64_t rev = 0;

    check_kind(kind);
    check_id(id);
    rev = if_match(request);
    xnote::api::Json body; // DELETE usually has no body: the author may come in the query

    if (!request.body.empty()) body = xnote::api::Json::parse(request.body);
    (void)fetch(*entry.store, kind, id);
    try {
        response.body = xnote::api::Json::data("null", entry.store->remove(kind, id, rev, author_of(request, &body)).rev);
    } catch (const utils::exception::IException& e) {
        if (is_conflict(e)) return conflict(*entry.store, kind, id, e);
        throw;
    }
    return response;
}
