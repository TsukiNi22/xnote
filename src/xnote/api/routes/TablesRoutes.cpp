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
##  @file TablesRoutes.cpp

File Description:
##  Routes of the tables: the query of the rows and the column changes
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/tables/Tables.hpp"
#include "xnote/notebook/tables/RowEngine.hpp"
#include "xnote/notebook/RepositoryRecords.hpp"
#include "xnote/api/routes/TablesRoutes.hpp"
#include "xnote/api/routes/HistoryTools.hpp"
#include "xnote/api/wire/Errors.hpp"
#include "xnote/api/wire/Json.hpp"
#include "xnote/api/wire/Wire.hpp"
#include <functional>
#include <cstdint>
#include <utility>
#include <string>

namespace {

using xnote::api::HistoryTools;
using xnote::api::Json;
using xnote::notebook::tables::RowEngine;

constexpr int REPEAT = 20; // filter, filter2 ... filter20: the query string of the server keeps the first value of a repeated name

std::vector<std::string> values(const xnote::server::Request& request, const std::string& name)
{
    std::vector<std::string> out;

    for (int i = 1; i <= REPEAT; i++) {
        const auto found = request.query.find(i == 1 ? name : name + std::to_string(i));

        if (found != request.query.end()) out.push_back(found->second);
    }
    return out;
}

[[noreturn]] void refuse(const std::string& rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookTableQuery, rule);
}

// Only a Notebook base has tables
xnote::api::Target notebookOnly(const xnote::api::Api& api, const xnote::server::Request& request, const bool write)
{
    const xnote::api::Target target = HistoryTools::target(api, request, write);

    if (HistoryTools::mode(target) != "notebook") throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookUnknownKind, "tables");
    return target;
}

xnote::notebook::tables::RowQuery query_of(const xnote::server::Request& request)
{
    xnote::notebook::tables::RowQuery out;
    const std::function<std::string(const std::string&)> text = [&request](const std::string& key) {
        const auto found = request.query.find(key);

        return found == request.query.end() ? std::string() : found->second;
    };
    const std::vector<std::string> filters = values(request, "filter");
    const std::vector<std::string> sorts = values(request, "sort");

    out.view = text("view");
    if (request.query.count("filter") != 0) {
        out.filters = std::vector<xnote::notebook::tables::Filter>();
        for (const std::string& one: filters)
            if (!one.empty()) out.filters->push_back(RowEngine::parseFilter(one));
    }
    if (request.query.count("sort") != 0) {
        out.sorts = std::vector<xnote::notebook::tables::Sort>();
        for (const std::string& one: sorts)
            if (!one.empty()) out.sorts->push_back(RowEngine::parseSort(one));
    }
    out.q = text("q");
    out.group = text("group");
    if (request.query.count("key") != 0) out.key = text("key");
    for (const std::string& one: values(request, "sum")) out.sums.push_back(RowEngine::parseSum(one));
    for (std::size_t from = 0, at = 0; from <= text("cols").size() && !text("cols").empty(); from = at + 1) {
        at = text("cols").find(',', from);
        const std::string name = text("cols").substr(from, at == std::string::npos ? std::string::npos : at - from);

        if (!name.empty()) out.cols.push_back(name);
        if (at == std::string::npos) break;
    }
    out.lang = text("lang");
    out.today = text("today");
    if (!text("limit").empty()) {
        const std::string limit = text("limit");

        if (limit.size() > 4 || limit.find_first_not_of("0123456789") != std::string::npos) refuse("limit is a number from 1 to 1000");
        out.limit = std::stoul(limit);
        if (out.limit == 0 || out.limit > 1000) out.limit = 1000;
    }
    if (!text("cursor").empty()) {
        const std::string cursor = text("cursor");

        if (cursor.size() > 9 || cursor.find_first_not_of("0123456789") != std::string::npos) refuse("cursor is the next of a previous page");
        out.offset = std::stoul(cursor);
    }
    return out;
}

std::string summaries_json(const xnote::notebook::tables::RowAnswer& answer)
{
    std::string out = "{";
    bool first = true;

    for (const std::pair<std::string, std::string>& one: answer.summaries) {
        out += std::string(first ? "" : ",") + Json::escape(one.first) + ":" + one.second;
        first = false;
    }
    return out + "}";
}

std::string bulk_json(const xnote::notebook::tables::BulkResult& result, const bool dry)
{
    std::string out = dry ? "{\"rows\":" : "{\"table\":" + xnote::api::Wire::record(result.table) + ",\"rows\":";

    out += std::to_string(result.rows) + ",\"cleared\":" + std::to_string(result.cleared);
    if (dry) {
        out += ",\"converted\":" + std::to_string(result.converted) + ",\"samples\":[";
        for (std::size_t i = 0; i < result.samples.size(); i++) out += (i == 0 ? "" : ",") + result.samples[i];
        out += "]";
    }
    return out + "}";
}

// The body of a column route: an object
Json body_of(const xnote::server::Request& request)
{
    Json body = request.body.empty() ? Json::parse("{}") : Json::parse(request.body);

    if (!body.isObject()) HistoryTools::badRequest("the body must be a JSON object");
    return body;
}

xnote::server::Handler guard(const xnote::api::TablesRoutes* self, xnote::server::Response (xnote::api::TablesRoutes::*route)(const xnote::server::Request&) const)
{
    return [self, route](const xnote::server::Request& request) {
        try {
            return (self->*route)(request);
        } catch (...) {
            return xnote::api::Errors::fromCurrent();
        }
    };
}

}

/* ------------------------------- setup ------------------------------- */

void xnote::api::TablesRoutes::install(xnote::server::Router& router)
{
    const std::string base = "/api/v1/b/{b}/tables/{t}";

    router.add(xnote::server::Method::Get, base + "/rows", guard(this, &xnote::api::TablesRoutes::rows_));
    router.add(xnote::server::Method::Post, base + "/columns/{c}/type", guard(this, &xnote::api::TablesRoutes::type_));
    router.add(xnote::server::Method::Delete, base + "/columns/{c}", guard(this, &xnote::api::TablesRoutes::removeColumn_));
    router.add(xnote::server::Method::Post, base + "/columns/{c}/options", guard(this, &xnote::api::TablesRoutes::options_));
}

void xnote::api::TablesRoutes::setPublisher(xnote::api::Publisher publisher)
{
    this->_publisher = std::move(publisher);
}

/* ------------------------------- the rows ------------------------------- */

xnote::server::Response xnote::api::TablesRoutes::rows_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = notebookOnly(this->_api, request, false);
    const std::string table = request.params.at("t");
    const xnote::notebook::tables::RowQuery query = query_of(request);
    xnote::storage::BaseWorker* worker = target.worker;

    HistoryTools::checkId(table);
    const std::pair<xnote::notebook::tables::RowAnswer, std::uint64_t> read = HistoryTools::wait(worker->submit([table, query](xnote::storage::Repository& repository) {
        xnote::notebook::RepositoryRecords records(repository);
        const std::uint64_t rev = repository.getChangeNumber();

        return std::make_pair(xnote::notebook::tables::Tables(records).query(table, query), rev);
    }));
    const xnote::notebook::tables::RowAnswer& answer = read.first;
    std::string out = "{\"data\":[";

    for (std::size_t i = 0; i < answer.rows.size(); i++) out += (i == 0 ? "" : ",") + xnote::api::Wire::record(answer.rows[i]);
    out += "],\"rev\":" + std::to_string(read.second) + ",\"next\":" + (answer.next == 0 ? std::string("null") : "\"" + std::to_string(answer.next) + "\"")
        + ",\"total\":" + std::to_string(answer.total) + ",\"tableRows\":" + std::to_string(answer.tableRows) + ",\"tableRev\":" + std::to_string(answer.tableRev);
    if (answer.grouped) {
        out += ",\"groups\":[";
        for (std::size_t i = 0; i < answer.groups.size(); i++) out += std::string(i == 0 ? "" : ",") + "{\"key\":" + Json::escape(answer.groups[i].key) + ",\"count\":" + std::to_string(answer.groups[i].count) + "}";
        out += "]";
    }
    if (!query.sums.empty()) out += ",\"summaries\":" + summaries_json(answer);
    return HistoryTools::ok(200, out + "}");
}

/* ------------------------------- the columns ------------------------------- */

xnote::server::Response xnote::api::TablesRoutes::type_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = notebookOnly(this->_api, request, true);
    const std::string table = request.params.at("t");
    const std::string column = request.params.at("c");
    const std::uint64_t current = HistoryTools::ifMatch(request);
    const Json body = body_of(request);
    const std::string type = body.getString("type").value_or("");
    const std::string targetTable = body.getString("target").value_or("");
    const std::string lang = body.getString("lang").value_or("");
    const std::string options = body.getRaw("options").value_or("");
    const std::string dry = body.getRaw("dryRun").value_or("false");
    xnote::storage::Author author;
    xnote::storage::BaseWorker* worker = target.worker;

    HistoryTools::checkId(table);
    if (type.empty()) HistoryTools::badRequest("type is required");
    if (dry != "true" && dry != "false") HistoryTools::badRequest("dryRun must be true or false");
    author.name = HistoryTools::author(&body, request);
    try {
        const std::pair<xnote::notebook::tables::BulkResult, std::uint64_t> done = HistoryTools::wait(worker->submit([=](xnote::storage::Repository& repository) {
            xnote::notebook::RepositoryRecords records(repository);
            const xnote::notebook::tables::BulkResult result = xnote::notebook::tables::Tables(records).retype(table, column, type, targetTable, options == "null" ? "" : options, dry == "true", lang, current, author);

            return std::make_pair(result, repository.getChangeNumber());
        }));

        if (dry == "false" && this->_publisher && (done.first.rows > 0 || done.first.table.rev > current))
            this->_publisher("table", "{\"base\":" + Json::escape(target.info.id) + ",\"table\":" + Json::escape(table) + ",\"op\":\"type\",\"rows\":" + std::to_string(done.first.rows) + ",\"rev\":" + std::to_string(done.first.table.rev) + ",\"author\":" + Json::escape(author.name) + "}");
        return HistoryTools::ok(200, Json::data(bulk_json(done.first, dry == "true"), done.second));
    } catch (const utils::exception::IException& e) {
        if (HistoryTools::isConflict(e)) return HistoryTools::conflict(*target.store, "tables", table, e);
        throw;
    }
}

xnote::server::Response xnote::api::TablesRoutes::removeColumn_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = notebookOnly(this->_api, request, true);
    const std::string table = request.params.at("t");
    const std::string column = request.params.at("c");
    const std::uint64_t current = HistoryTools::ifMatch(request);
    xnote::storage::Author author;
    xnote::storage::BaseWorker* worker = target.worker;

    HistoryTools::checkId(table);
    author.name = HistoryTools::author(nullptr, request);
    try {
        const std::pair<xnote::notebook::tables::BulkResult, std::uint64_t> done = HistoryTools::wait(worker->submit([=](xnote::storage::Repository& repository) {
            xnote::notebook::RepositoryRecords records(repository);
            const xnote::notebook::tables::BulkResult result = xnote::notebook::tables::Tables(records).removeColumn(table, column, current, author);

            return std::make_pair(result, repository.getChangeNumber());
        }));

        if (this->_publisher)
            this->_publisher("table", "{\"base\":" + Json::escape(target.info.id) + ",\"table\":" + Json::escape(table) + ",\"op\":\"delete_column\",\"rows\":" + std::to_string(done.first.rows) + ",\"rev\":" + std::to_string(done.first.table.rev) + ",\"author\":" + Json::escape(author.name) + "}");
        return HistoryTools::ok(200, Json::data(bulk_json(done.first, false), done.second));
    } catch (const utils::exception::IException& e) {
        if (HistoryTools::isConflict(e)) return HistoryTools::conflict(*target.store, "tables", table, e);
        throw;
    }
}

xnote::server::Response xnote::api::TablesRoutes::options_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = notebookOnly(this->_api, request, true);
    const std::string table = request.params.at("t");
    const std::string column = request.params.at("c");
    const std::uint64_t current = HistoryTools::ifMatch(request);
    const Json body = body_of(request);
    const std::string from = body.getString("from").value_or("");
    const std::string to = body.getString("to").value_or("");
    xnote::storage::Author author;
    xnote::storage::BaseWorker* worker = target.worker;

    HistoryTools::checkId(table);
    if (from.empty() || to.empty()) HistoryTools::badRequest("from and to are required texts");
    author.name = HistoryTools::author(&body, request);
    try {
        const std::pair<xnote::notebook::tables::BulkResult, std::uint64_t> done = HistoryTools::wait(worker->submit([=](xnote::storage::Repository& repository) {
            xnote::notebook::RepositoryRecords records(repository);
            const xnote::notebook::tables::BulkResult result = xnote::notebook::tables::Tables(records).renameOption(table, column, from, to, current, author);

            return std::make_pair(result, repository.getChangeNumber());
        }));

        if (this->_publisher)
            this->_publisher("table", "{\"base\":" + Json::escape(target.info.id) + ",\"table\":" + Json::escape(table) + ",\"op\":\"options\",\"rows\":" + std::to_string(done.first.rows) + ",\"rev\":" + std::to_string(done.first.table.rev) + ",\"author\":" + Json::escape(author.name) + "}");
        return HistoryTools::ok(200, Json::data(bulk_json(done.first, false), done.second));
    } catch (const utils::exception::IException& e) {
        if (HistoryTools::isConflict(e)) return HistoryTools::conflict(*target.store, "tables", table, e);
        throw;
    }
}
