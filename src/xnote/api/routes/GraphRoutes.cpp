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
##  @file GraphRoutes.cpp
File Description:
##  GET /b/{b}/graph
\**************************************************************/
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/graph/RepositorySource.hpp"
#include "xnote/graph/GraphBuilder.hpp"
#include "xnote/api/routes/HistoryTools.hpp"
#include "xnote/api/routes/GraphRoutes.hpp"
#include "xnote/graph/GraphType.hpp"
#include "xnote/api/wire/Errors.hpp"
#include "xnote/api/wire/Json.hpp"
#include <cstdint>
#include <utility>
#include <string>

/* ------------------------------- helpers ------------------------------- */

namespace {

// A category name: the rule of a kind, plus the virtual ones
void check_name(const std::string& name)
{
    bool valid = !name.empty() && name.size() <= 32;

    for (const char c: name)
        valid = valid && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_');
    if (!valid) throw utils::exception::ErrorException(utils::exception::ExternalCode::GraphInvalidQuery, "invalid category name");
}

std::uint64_t read_number(const std::string& text, const char* what)
{
    std::uint64_t value = 0;

    if (text.empty() || text.size() > 9) throw utils::exception::ErrorException(utils::exception::ExternalCode::GraphInvalidQuery, std::string(what) + ": not a number");
    for (const char c: text) {
        if (c < '0' || c > '9') throw utils::exception::ErrorException(utils::exception::ExternalCode::GraphInvalidQuery, std::string(what) + ": not a number");
        value = value * 10 + static_cast<std::uint64_t>(c - '0');
    }
    return value;
}

xnote::graph::Query query_of(const xnote::server::Request& request)
{
    xnote::graph::Query query;
    const std::string view = xnote::api::HistoryTools::query(request, "view");
    const std::string depth = xnote::api::HistoryTools::query(request, "depth");
    const std::string limit = xnote::api::HistoryTools::query(request, "limit");

    if (view == "categories") query.view = xnote::graph::View::Categories;
    else if (!view.empty() && view != "nodes") throw utils::exception::ErrorException(utils::exception::ExternalCode::GraphInvalidQuery, "view: nodes or categories");
    query.categories = xnote::api::HistoryTools::csv(xnote::api::HistoryTools::query(request, "categories"), xnote::graph::MAX_NAMES, "categories");
    query.open = xnote::api::HistoryTools::csv(xnote::api::HistoryTools::query(request, "open"), xnote::graph::MAX_NAMES, "open");
    for (const std::string& name: query.categories)
        check_name(name);
    for (const std::string& name: query.open)
        check_name(name);
    query.around = xnote::api::HistoryTools::query(request, "around");
    if (query.around.size() > 300) throw utils::exception::ErrorException(utils::exception::ExternalCode::GraphInvalidQuery, "around: too long");
    if (!depth.empty()) {
        query.depth = static_cast<int>(read_number(depth, "depth"));
        query.depthGiven = true;
    }
    if (!limit.empty()) query.limit = static_cast<std::size_t>(read_number(limit, "limit"));
    return query;
}

std::string node_json(const xnote::graph::Node& node)
{
    using xnote::api::Json;

    return "{\"id\":" + Json::escape(node.id) + ",\"category\":" + Json::escape(node.category) + ",\"kind\":" + Json::escape(node.kind)
        + ",\"ref\":" + (node.refKind.empty() ? std::string("null") : "{\"kind\":" + Json::escape(node.refKind) + ",\"id\":" + Json::escape(node.refId) + "}")
        + ",\"label\":" + (node.label.empty() ? std::string("null") : node.label) + ",\"layer\":" + std::to_string(node.layer) + ",\"weight\":" + std::to_string(node.weight)
        + ",\"count\":" + (node.kind == "category" ? std::to_string(node.count) : std::string("null")) + ",\"info\":" + (node.info.empty() ? std::string("null") : node.info) + "}";
}

std::string edge_json(const xnote::graph::Edge& edge)
{
    using xnote::api::Json;

    return "{\"from\":" + Json::escape(edge.from) + ",\"to\":" + Json::escape(edge.to) + ",\"kind\":" + Json::escape(edge.kind) + ",\"weak\":" + (edge.weak ? "true" : "false")
        + ",\"label\":" + (edge.label.empty() ? std::string("null") : edge.label) + ",\"count\":" + (edge.count == 0 ? std::string("null") : std::to_string(edge.count)) + "}";
}

std::string graph_json(const xnote::graph::Graph& graph)
{
    std::string out = "{\"mode\":" + xnote::api::Json::escape(graph.mode) + ",\"view\":" + (graph.view == xnote::graph::View::Nodes ? "\"nodes\"" : "\"categories\"") + ",\"nodes\":[";
    bool first = true;

    for (const xnote::graph::Node& node: graph.nodes) {
        out += (first ? "" : ",") + node_json(node);
        first = false;
    }
    out += "],\"edges\":[";
    first = true;
    for (const xnote::graph::Edge& edge: graph.edges) {
        out += (first ? "" : ",") + edge_json(edge);
        first = false;
    }
    out += "],\"categories\":[";
    first = true;
    for (const xnote::graph::Category& category: graph.categories) {
        out += std::string(first ? "" : ",") + "{\"category\":" + xnote::api::Json::escape(category.category) + ",\"layer\":" + std::to_string(category.layer) + ",\"count\":" + std::to_string(category.count) + ",\"shown\":" + std::to_string(category.shown) + "}";
        first = false;
    }
    return out + "],\"truncated\":" + (graph.truncated ? "true" : "false") + ",\"total\":{\"nodes\":" + std::to_string(graph.totalNodes) + ",\"edges\":" + std::to_string(graph.totalEdges) + "}}";
}

}

/* ------------------------------- routes ------------------------------- */

void xnote::api::GraphRoutes::install(xnote::server::Router& router)
{
    router.add(xnote::server::Method::Get, "/api/v1/b/{b}/graph", [this](const xnote::server::Request& request) {
        try {
            return this->get_(request);
        } catch (...) {
            return xnote::api::Errors::fromCurrent();
        }
    });
}

xnote::server::Response xnote::api::GraphRoutes::get_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = xnote::api::HistoryTools::target(this->_api, request, false);
    const std::string mode = xnote::api::HistoryTools::mode(target);
    const xnote::graph::Query query = query_of(request);
    xnote::storage::BaseWorker* worker = target.worker;

    if (mode == "vault") throw utils::exception::ErrorException(utils::exception::ExternalCode::GraphUnsupported);
    std::pair<xnote::graph::Graph, std::uint64_t> built = xnote::api::HistoryTools::wait(worker->submit([worker, mode, query](xnote::storage::Repository& repository) {
        const xnote::graph::RepositorySource source(repository, worker->getBase());
        const xnote::graph::GraphBuilder builder(mode);

        return std::make_pair(builder.build(source, mode, query), repository.getChangeNumber());
    }));

    return xnote::api::HistoryTools::ok(200, xnote::api::Json::data(graph_json(built.first), built.second));
}
