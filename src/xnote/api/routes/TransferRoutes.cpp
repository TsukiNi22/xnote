/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file TransferRoutes.cpp

File Description:
##  Export, import and migration over the API
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/api/routes/TransferRoutes.hpp"
#include "xnote/api/routes/BasesBody.hpp" // xnote::api::BasesBody
#include "xnote/migration/Migration.hpp"  // xnote::migration
#include "xnote/api/wire/Errors.hpp"      // xnote::api::Errors
#include "xnote/transfer/Import.hpp"      // xnote::transfer::readImport, apply
#include "xnote/api/wire/Json.hpp"        // xnote::api::Json::escape
#include "xnote/core/json/Doc.hpp"        // xnote::json::Doc
#include <functional>                     // std::function
#include <algorithm>                      // std::min
#include <yyjson.h>                       // yyjson_mut_arr_foreach

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::api::BasesBody;
using xnote::api::Json;
using xnote::json::Doc;
using xnote::server::Request;
using xnote::server::Response;
namespace transfer = xnote::transfer;
namespace migration = xnote::migration;

namespace {
// A body with a passphrase: the JSON without it, and the passphrase apart
struct Body {
    Doc doc;
    xnote::crypto::SecureBuffer passphrase;

    std::string text(const std::string_view key) const      {return std::string(Doc::text(this->doc.root(), key).value_or(""));};
    bool flag(const std::string_view key) const             {return Doc::flag(this->doc.root(), key);};
    const xnote::crypto::SecureBuffer* password(void) const {return this->passphrase.empty() ? nullptr : &this->passphrase;};

    std::vector<std::string> list(const std::string_view key) const
    {
        std::vector<std::string> out;
        yyjson_mut_val* array = Doc::member(this->doc.root(), key);
        yyjson_mut_val* item = nullptr;
        std::size_t index = 0;
        std::size_t count = 0;

        yyjson_mut_arr_foreach(array, index, count, item)
            if (yyjson_mut_is_str(item)) out.emplace_back(yyjson_mut_get_str(item));
        return out;
    }
};

Body body_of(const std::string_view raw)
{
    xnote::api::BasesBodyParts parts = BasesBody::split(raw);
    std::optional<Doc> doc = Doc::parse(parts.redacted);

    if (!doc) throw ErrorException(ExternalCode::ApiBadRequest, "the body must be a JSON object");
    return {std::move(*doc), std::move(parts.passphrase)};
}

std::string_view secret_of(const Request& request)
{
    if (request.secret == nullptr) throw ErrorException(ExternalCode::ApiBadRequest, "body expected");
    return transfer::textOf(*request.secret);
}

std::string strings(const std::vector<std::string>& values)
{
    std::string out = "[";

    for (const std::string& value: values)
        out += (out.size() > 1 ? "," : "") + Json::escape(value);
    return out + "]";
}

std::string counts(const std::map<std::string, std::size_t>& values)
{
    std::string out = "{";

    for (const auto &[kind, count]: values)
        out += (out.size() > 1 ? "," : "") + Json::escape(kind) + ":" + std::to_string(count);
    return out + "}";
}

std::string report_members(const transfer::Report& report)
{
    return "\"created\":" + std::to_string(report.created) + ",\"replaced\":" + std::to_string(report.replaced) + ",\"skipped\":" + std::to_string(report.skipped)
        + ",\"refused\":" + std::to_string(report.refused) + ",\"attachments\":" + std::to_string(report.attachments) + ",\"warnings\":" + strings(report.warnings);
}

Response answer(const std::string& data)
{
    Response response;

    response.headers["Cache-Control"] = "no-store";
    response.body = "{\"data\":{" + data + "}}";
    return response;
}

// RFC 6266: an ASCII fallback and the UTF-8 name, nothing that could break the header
std::string disposition(const std::string& name)
{
    static constexpr std::string_view HEX = "0123456789ABCDEF";
    std::string plain;
    std::string encoded;

    for (const char c: name) {
        const unsigned char byte = static_cast<unsigned char>(c);
        const bool safe = std::isalnum(byte) != 0 || std::string_view("._- ").find(c) != std::string_view::npos;

        plain.push_back(safe && byte < 128 ? c : '_');
        if (safe && byte < 128 && c != ' ') encoded.push_back(c);
        else encoded += {'%', HEX[byte >> 4], HEX[byte & 15]};
    }
    return "attachment; filename=\"" + plain + "\"; filename*=UTF-8''" + encoded;
}

// The import body: one JSON line, then the bytes of the file
std::pair<Body, transfer::Parsed> import_of(const Request& request)
{
    const std::string_view raw = secret_of(request);
    const std::size_t end = raw.find('\n');

    if (end == std::string_view::npos) throw ErrorException(ExternalCode::ApiBadRequest, "a JSON line, then the file");
    Body body = body_of(raw.substr(0, end));
    transfer::File file;

    file.name = body.text("name");
    file.bytes.append(transfer::bytesOf(raw.substr(end + 1)));
    transfer::Parsed parsed = transfer::readImport(std::move(file), body.password(), body.text("format"));

    return {std::move(body), std::move(parsed)};
}
} // namespace

transfer::Base xnote::api::TransferRoutes::base_(const std::string& id, const bool write) const
{
    xnote::api::BaseInfo info;
    xnote::api::IRecordStore* store = nullptr;

    if (!this->_api.find(id, info, store)) throw ErrorException(ExternalCode::ApiBaseNotFound);
    if (write && info.readOnly) throw ErrorException(ExternalCode::StorageReadOnly);
    return {info.mode, info.displayName.empty() ? info.alias : info.displayName, store, this->_api.blobsOf(id), info.level >= 2, info.level};
}

Response xnote::api::TransferRoutes::export_(const Request& request) const
{
    const Body body = body_of(secret_of(request));
    const transfer::Base base = this->base_(request.params.at("b"), false);
    transfer::Selection selection;
    transfer::ExportRequest wanted;
    yyjson_mut_val* level = Doc::member(body.doc.root(), "level");

    selection.kinds = body.list("kinds");
    selection.attachments = !yyjson_mut_is_false(Doc::member(body.doc.root(), "attachments"));
    wanted.format = body.text("format");
    wanted.container = transfer::container::typeOf(body.text("container").empty() ? "plain" : body.text("container"));
    if (yyjson_mut_is_uint(level)) wanted.level = static_cast<int>(std::min<std::uint64_t>(yyjson_mut_get_uint(level), 9));
    wanted.password = body.password();
    wanted.confirmClear = body.flag("confirmClear");
    wanted.confirmClearAgain = body.flag("confirmClearAgain");
    transfer::Exported exported = transfer::exportBase(base, selection, wanted);
    // The file is sent from a wiping buffer: no copy of clear content in a std::string
    const std::shared_ptr<xnote::crypto::SecureBuffer> bytes = std::make_shared<xnote::crypto::SecureBuffer>(std::move(exported.file.bytes));
    Response response;

    response.contentType = "application/octet-stream";
    response.headers["Cache-Control"] = "no-store";
    response.headers["Content-Disposition"] = disposition(exported.file.name);
    response.headers["X-Xnote-Warnings"] = std::to_string(exported.warnings.size());
    response.source = std::make_shared<xnote::server::Source>();
    response.source->length = bytes->size();
    response.source->read = [bytes](const std::uint64_t offset, const std::uint64_t count, const std::function<void(const std::span<const std::uint8_t> piece)>& sink) -> void {
        sink(bytes->span().subspan(offset, std::min<std::uint64_t>(count, bytes->size() - offset)));
    };
    return response;
}

Response xnote::api::TransferRoutes::inspect_(const Request& request) const
{
    const auto [body, parsed] = import_of(request);
    const transfer::Dataset& dataset = parsed.dataset;
    const std::string target = body.text("base");
    transfer::Preview preview;

    if (target.empty()) {
        for (const xnote::storage::Record& record: dataset.records)
            preview.counts[record.kind]++;
    } else preview = transfer::preview(dataset, this->base_(target, false));
    return answer("\"format\":" + Json::escape(parsed.format) + ",\"mode\":" + Json::escape(dataset.mode) + ",\"counts\":" + counts(preview.counts)
        + ",\"attachments\":" + std::to_string(dataset.attachments.size()) + ",\"conflicts\":" + std::to_string(preview.conflictCount)
        + ",\"titles\":" + strings(preview.conflicts) + ",\"warnings\":" + strings(dataset.warnings));
}

Response xnote::api::TransferRoutes::import_(const Request& request) const
{
    auto [body, parsed] = import_of(request);
    const transfer::Base base = this->base_(body.text("base"), true);
    transfer::Selection selection;

    selection.kinds = body.list("kinds");
    selection.attachments = !yyjson_mut_is_false(Doc::member(body.doc.root(), "attachments"));
    transfer::Report report = transfer::apply(parsed.dataset, base, selection, transfer::conflictOf(body.text("conflict")), {});

    report.warnings.insert(report.warnings.end(), parsed.dataset.warnings.begin(), parsed.dataset.warnings.end());
    return answer(report_members(report));
}

Response xnote::api::TransferRoutes::plan_(const Request& request) const
{
    const Body body = body_of(request.body);
    const transfer::Base source = this->base_(body.text("from"), false);
    const std::string to = body.text("to");
    const transfer::Base target = this->base_(to, false);
    const migration::Plan plan = migration::planOf(source.mode, target.mode);
    std::map<std::string, std::size_t> dry;

    if (plan.change == migration::Change::Possible && !source.sensitive) {
        for (const xnote::storage::Record& record: migration::convert(transfer::collect(source, {}), target.mode).records)
            dry[record.kind]++;
    }
    const char* const change = plan.change == migration::Change::Possible ? "possible" : plan.change == migration::Change::Impossible ? "impossible" : "same";

    return answer(std::string("\"change\":\"") + change + "\",\"reason\":" + Json::escape(plan.reason) + ",\"warnings\":" + strings(plan.warnings)
        + ",\"confirmations\":" + std::to_string(plan.confirmations) + ",\"decrypt\":" + (plan.decrypt ? "true" : "false") + ",\"lossy\":" + (plan.lossy ? "true" : "false")
        + ",\"blocked\":" + (source.sensitive ? "true" : "false") + ",\"counts\":" + counts(dry));
}

Response xnote::api::TransferRoutes::migrate_(const Request& request) const
{
    const Body body = body_of(secret_of(request));
    const transfer::Base source = this->base_(body.text("from"), false);
    const transfer::Base target = this->base_(body.text("to"), true);
    migration::Request wanted;

    // A bit of protection of the source the target has not: the data would end less protected than the user chose
    if (request.remote && (source.level & ~target.level) != 0) return xnote::api::Errors::protectionHostOnly();

    if (this->_api.installFolder().empty()) throw ErrorException(ExternalCode::TransferFailure, "no folder for the backup: nothing is migrated");
    wanted.password = body.password();
    wanted.backups = this->_api.installFolder() / "backups";
    wanted.confirm = body.flag("confirm");
    wanted.confirmAgain = body.flag("confirmAgain");
    const migration::Result result = migration::run(source, target, wanted, {});

    return answer("\"backup\":" + Json::escape(result.backup.string()) + "," + report_members(result.report));
}

void xnote::api::TransferRoutes::install(xnote::server::Router& router)
{
    const std::function<void(const std::string&, Response (xnote::api::TransferRoutes::*)(const Request&) const)> add = [this, &router](const std::string& path, Response (xnote::api::TransferRoutes::*route)(const Request&) const) {
        router.add(xnote::server::Method::Post, path, [this, route](const Request& request) {
            try {
                return (this->*route)(request);
            } catch (...) {
                return xnote::api::Errors::fromCurrent();
            }
        });
    };

    add("/api/v1/b/{b}/export", &xnote::api::TransferRoutes::export_);
    add("/api/v1/import/inspect", &xnote::api::TransferRoutes::inspect_);
    add("/api/v1/import/run", &xnote::api::TransferRoutes::import_);
    add("/api/v1/migration/plan", &xnote::api::TransferRoutes::plan_);
    add("/api/v1/migration/run", &xnote::api::TransferRoutes::migrate_);
}
