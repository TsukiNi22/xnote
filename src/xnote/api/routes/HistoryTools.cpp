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
##  @file HistoryTools.cpp
File Description:
##  Helpers of the graph, history and purge routes
\**************************************************************/
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/StorageType.hpp"
#include "xnote/api/IWorkerAccess.hpp"
#include "xnote/api/routes/HistoryTools.hpp"
#include "xnote/api/wire/Errors.hpp"
#include <functional>
#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#define XNOTE_AUTHOR_MAX 128 // bytes of an author name

/* ------------------------------- base ------------------------------- */

xnote::api::Target xnote::api::HistoryTools::target(const xnote::api::Api& api, const xnote::server::Request& request, const bool write)
{
    xnote::api::Target out;

    if (!api.find(request.params.at("b"), out.info, out.store) || out.store == nullptr) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBaseNotFound);
    if (write && out.info.readOnly) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageReadOnly);
    xnote::api::IWorkerAccess* access = dynamic_cast<xnote::api::IWorkerAccess*>(out.store);

    if (access == nullptr) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerNotFound);
    out.worker = &access->getWorker();
    return out;
}

std::string xnote::api::HistoryTools::mode(const xnote::api::Target& target)
{
    switch (target.worker->getBase().getMode()) {
        case xnote::storage::Mode::Notebook: return "notebook";
        case xnote::storage::Mode::Profiler: return "profiler";
        case xnote::storage::Mode::Vault: return "vault";
    }
    return "notebook";
}

/* ------------------------------- parameters ------------------------------- */

void xnote::api::HistoryTools::badRequest(const std::string& detail)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, detail);
}

std::string xnote::api::HistoryTools::query(const xnote::server::Request& request, const std::string& key)
{
    const auto it = request.query.find(key);

    return it == request.query.end() ? std::string() : it->second;
}

std::uint64_t xnote::api::HistoryTools::number(const std::string& text, const char* what)
{
    std::uint64_t value = 0;

    if (text.empty() || text.size() > 18) xnote::api::HistoryTools::badRequest(std::string("invalid ") + what);
    for (const char c: text) {
        if (c < '0' || c > '9') xnote::api::HistoryTools::badRequest(std::string("invalid ") + what);
        value = value * 10 + static_cast<std::uint64_t>(c - '0');
    }
    return value;
}

std::uint64_t xnote::api::HistoryTools::ifMatch(const xnote::server::Request& request)
{
    const auto it = request.headers.find("if-match");
    std::string text;

    if (it == request.headers.end()) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiPreconditionRequired);
    text = it->second;
    if (text.size() >= 2 && text.front() == '"' && text.back() == '"') text = text.substr(1, text.size() - 2);
    return xnote::api::HistoryTools::number(text, "If-Match");
}

std::string xnote::api::HistoryTools::author(const xnote::api::Json* body, const xnote::server::Request& request)
{
    std::optional<std::string> name;

    if (body != nullptr && body->has("author")) {
        name = body->getString("author");
        if (!name) xnote::api::HistoryTools::badRequest("author must be a string");
    } else if (request.query.contains("author")) name = request.query.at("author");
    if (!name || name->empty()) return "user";
    if (name->size() > XNOTE_AUTHOR_MAX) xnote::api::HistoryTools::badRequest("author is too long");
    return *name;
}

std::vector<std::string> xnote::api::HistoryTools::csv(const std::string& text, const std::size_t max, const char* what)
{
    std::vector<std::string> out;
    std::size_t from = 0;

    while (from < text.size()) {
        std::size_t to = text.find(',', from);

        if (to == std::string::npos) to = text.size();
        if (to > from) out.push_back(text.substr(from, to - from));
        from = to + 1;
    }
    if (out.size() > max) xnote::api::HistoryTools::badRequest(std::string(what) + ": too many names");
    return out;
}

void xnote::api::HistoryTools::checkKind(const std::string& kind)
{
    static const std::vector<std::string> reserved = {"events", "search", "complete", "blobs", "export", "osint", "graph", "trash", "purge", "settings", "palette"};
    bool valid = !kind.empty() && kind.size() <= 32;

    for (const char c: kind)
        valid = valid && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_');
    if (!valid || std::find(reserved.begin(), reserved.end(), kind) != reserved.end()) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageInvalidKind);
}

void xnote::api::HistoryTools::checkId(const std::string& id)
{
    bool valid = !id.empty() && id.size() <= 128 && id.front() != '.';

    for (const char c: id)
        valid = valid && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-');
    if (!valid) xnote::api::HistoryTools::badRequest("invalid record id");
}

std::int64_t xnote::api::HistoryTools::parseIso(const std::string& text)
{
    int part[7] = {0, 0, 0, 0, 0, 0, 0}; // year month day hour minute second millisecond
    std::size_t at = 0;
    const std::function<int(const std::size_t)> digits = [&](const std::size_t count) {
        int value = 0;

        if (at + count > text.size()) xnote::api::HistoryTools::badRequest("invalid date");
        for (std::size_t i = 0; i < count; ++i, ++at) {
            if (text[at] < '0' || text[at] > '9') xnote::api::HistoryTools::badRequest("invalid date");
            value = value * 10 + (text[at] - '0');
        }
        return value;
    };
    const std::function<void(const char)> expect = [&](const char c) {
        if (at >= text.size() || text[at] != c) xnote::api::HistoryTools::badRequest("invalid date");
        ++at;
    };

    part[0] = digits(4);
    expect('-');
    part[1] = digits(2);
    expect('-');
    part[2] = digits(2);
    if (at < text.size()) {
        expect('T');
        part[3] = digits(2);
        expect(':');
        part[4] = digits(2);
        expect(':');
        part[5] = digits(2);
        if (at < text.size() && text[at] == '.') {
            ++at;
            part[6] = digits(3);
        }
        expect('Z');
        if (at != text.size()) xnote::api::HistoryTools::badRequest("invalid date");
    }
    if (part[0] < 1970 || part[1] < 1 || part[1] > 12 || part[2] < 1 || part[2] > 31 || part[3] > 23 || part[4] > 59 || part[5] > 60) xnote::api::HistoryTools::badRequest("invalid date");
    // days since 1970-01-01 (civil calendar algorithm)
    const int year = part[0] - (part[1] <= 2 ? 1 : 0);
    const int era = year / 400;
    const int yoe = year - era * 400;
    const int doy = (153 * (part[1] + (part[1] > 2 ? -3 : 9)) + 2) / 5 + part[2] - 1;
    const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    const std::int64_t days = static_cast<std::int64_t>(era) * 146097 + doe - 719468;

    return ((days * 24 + part[3]) * 60 + part[4]) * 60000 + static_cast<std::int64_t>(part[5]) * 1000 + part[6];
}

/* ------------------------------- answers ------------------------------- */

xnote::server::Response xnote::api::HistoryTools::ok(const int status, const std::string& body)
{
    xnote::server::Response response;

    response.status = status;
    response.body = body;
    return response;
}

bool xnote::api::HistoryTools::isConflict(const utils::exception::IException& e)
{
    return e.getCode() == static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::StorageConflict);
}

xnote::server::Response xnote::api::HistoryTools::conflict(const xnote::api::IRecordStore& store, const std::string& kind, const std::string& id, const utils::exception::IException& e)
{
    xnote::api::Failure failure = xnote::api::Errors::describe(e);
    const std::optional<xnote::storage::Record> current = store.get(kind, id);

    if (current) failure.info = "{\"rev\":" + std::to_string(current->rev) + "}";
    return xnote::api::Errors::response(failure);
}
