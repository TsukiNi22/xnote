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
##  @file ProfilerRoutes.cpp

File Description:
##  Routes of the Profiler
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/api/routes/ProfilerRoutes.hpp"
#include "xnote/api/routes/HistoryTools.hpp"
#include "xnote/profiler/answer/Answer.hpp"
#include "xnote/profiler/text/Request.hpp"
#include "xnote/profiler/date/Date.hpp"
#include "xnote/api/wire/Errors.hpp"
#include "xnote/core/json/Doc.hpp"
#include "xnote/api/wire/Json.hpp"
#include <functional>
#include <optional>

#define XNOTE_TEXT_BODY (256 * 1024) // bytes of a text tool request

namespace {

using xnote::api::HistoryTools;
using xnote::api::Json;

// The base of the request, which must be a Profiler base
xnote::api::Target profiler_of(const xnote::api::Api& api, const xnote::server::Request& request)
{
    const xnote::api::Target target = HistoryTools::target(api, request, false);

    if (HistoryTools::mode(target) != "profiler") throw utils::exception::ErrorException(utils::exception::ExternalCode::ProfilerUnsupported);
    return target;
}

std::vector<xnote::storage::Record> all(const xnote::api::Target& target, const std::string& kind)
{
    xnote::storage::Query query;

    query.kind = kind;
    return target.store->list(query).records;
}

xnote::profiler::Dossier dossier_of(const xnote::api::Target& target)
{
    return xnote::profiler::Dossier(all(target, "entities"), all(target, "relations"), all(target, "events"), all(target, "sources"));
}

const xnote::profiler::Entity& entity_of(const xnote::profiler::Dossier& dossier, const std::string& id)
{
    const xnote::profiler::Entity* entity = dossier.entity(id);

    if (entity == nullptr) throw utils::exception::ErrorException(utils::exception::ExternalCode::ProfilerEntityNotFound);
    return *entity;
}

}

xnote::server::Response xnote::api::ProfilerRoutes::goto_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = profiler_of(this->_api, request);
    const std::string id = HistoryTools::query(request, "entity");
    const std::string born = id.empty() ? std::string() : entity_of(dossier_of(target), id).born;
    const xnote::profiler::date::Goto found = xnote::profiler::date::parseGoto(HistoryTools::query(request, "q"), born, xnote::profiler::date::today());
    std::string out = "{\"ok\":" + std::string(found.ok ? "true" : "false");

    if (!found.ok) return this->data_(out + ",\"reason\":" + Json::escape(found.reason) + "}");
    out += ",\"kind\":" + Json::escape(found.kind) + ",\"date\":" + Json::escape(found.date) + ",\"level\":" + Json::escape(found.level);
    out += ",\"value\":" + (found.value ? std::to_string(*found.value) : std::string("null")) + "}";
    return this->data_(out);
}

xnote::server::Response xnote::api::ProfilerRoutes::answer_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = profiler_of(this->_api, request);
    const std::string question = HistoryTools::query(request, "q");

    if (question.empty() || question.size() > 512) throw utils::exception::ErrorException(utils::exception::ExternalCode::ProfilerInvalidRequest, "q: 1 to 512 bytes");
    const xnote::profiler::Dossier dossier = dossier_of(target);

    return this->data_(xnote::profiler::answer(dossier, entity_of(dossier, HistoryTools::query(request, "entity")), question, xnote::profiler::date::today()));
}

xnote::server::Response xnote::api::ProfilerRoutes::sheet_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = profiler_of(this->_api, request);
    const xnote::profiler::Dossier dossier = dossier_of(target);

    return this->data_(xnote::profiler::sheet(dossier, entity_of(dossier, HistoryTools::query(request, "entity")), xnote::profiler::date::today()));
}

xnote::server::Response xnote::api::ProfilerRoutes::text_(const xnote::server::Request& request) const
{
    if (request.body.size() > XNOTE_TEXT_BODY) throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerPayloadTooLarge);
    return this->data_(xnote::profiler::text::rewrite(request.body));
}

void xnote::api::ProfilerRoutes::install(xnote::server::Router& router)
{
    const std::function<void(const xnote::server::Method, const std::string&, xnote::server::Response (xnote::api::ProfilerRoutes::*)(const xnote::server::Request&) const)> add = [this, &router](const xnote::server::Method method, const std::string& path, xnote::server::Response (xnote::api::ProfilerRoutes::*route)(const xnote::server::Request&) const) {
        router.add(method, path, [this, route](const xnote::server::Request& request) {
            try {
                return (this->*route)(request);
            } catch (...) {
                return xnote::api::Errors::fromCurrent();
            }
        });
    };

    add(xnote::server::Method::Get, "/api/v1/b/{b}/profiler/goto", &xnote::api::ProfilerRoutes::goto_);
    add(xnote::server::Method::Get, "/api/v1/b/{b}/profiler/answer", &xnote::api::ProfilerRoutes::answer_);
    add(xnote::server::Method::Get, "/api/v1/b/{b}/profiler/sheet", &xnote::api::ProfilerRoutes::sheet_);
    router.add(xnote::server::Method::Get, "/api/v1/profiler/text/sets", &xnote::api::ProfilerRoutes::sets_);
    add(xnote::server::Method::Post, "/api/v1/profiler/text", &xnote::api::ProfilerRoutes::text_);
}
