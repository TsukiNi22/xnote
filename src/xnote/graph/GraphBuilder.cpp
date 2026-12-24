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
##  @file GraphBuilder.cpp
File Description:
##  Builds the graph of a base and applies a query to it
\**************************************************************/
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/graph/NotebookProvider.hpp"
#include "xnote/graph/ProfilerProvider.hpp"
#include "xnote/graph/EdgeProvider.hpp"
#include "xnote/graph/GraphBuilder.hpp"
#include "xnote/graph/GraphType.hpp"
#include "xnote/graph/Model.hpp"
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <utility>
#include <string>
#include <vector>
#include <deque>
#include <map>

/* ------------------------------- helpers ------------------------------- */

namespace {

[[noreturn]] void invalid(const std::string& detail)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::GraphInvalidQuery, detail);
}

// Every name of the query must be a category of the graph
void check_names(const std::vector<std::string>& names, const std::vector<xnote::graph::Category>& categories, const char* what)
{
    if (names.size() > xnote::graph::MAX_NAMES) invalid(std::string(what) + ": over " + std::to_string(xnote::graph::MAX_NAMES) + " names");
    for (const std::string& name: names) {
        const bool known = std::any_of(categories.begin(), categories.end(), [&name](const xnote::graph::Category& category) {return category.category == name;});

        if (!known) invalid(std::string(what) + ": unknown category '" + name.substr(0, 40) + "'");
    }
}

void check_query(const xnote::graph::Query& query)
{
    if (query.limit < 1 || query.limit > xnote::graph::MAX_LIMIT) invalid("limit: 1 to " + std::to_string(xnote::graph::MAX_LIMIT));
    if (query.depth < 1 || query.depth > xnote::graph::MAX_DEPTH) invalid("depth: 1 to " + std::to_string(xnote::graph::MAX_DEPTH));
    if (query.depthGiven && query.around.empty()) invalid("depth: needs around");
    if (!query.open.empty() && query.view != xnote::graph::View::Categories) invalid("open: needs view=categories");
}

}

/* ------------------------------- setup ------------------------------- */

xnote::graph::GraphBuilder::GraphBuilder(const std::string& mode)
{
    if (mode == "notebook") this->_providers.push_back(std::make_unique<xnote::graph::NotebookProvider>());
    if (mode == "profiler") this->_providers.push_back(std::make_unique<xnote::graph::ProfilerProvider>());
}

/* ------------------------------- build ------------------------------- */

xnote::graph::Graph xnote::graph::GraphBuilder::build(const xnote::graph::IGraphSource& source, const std::string& mode, const xnote::graph::Query& query) const
{
    xnote::graph::Model model(source);
    xnote::graph::Graph out;

    check_query(query);
    for (const std::unique_ptr<xnote::graph::IProvider>& provider: this->_providers)
        provider->provide(model);
    xnote::graph::EdgeProvider().provide(model);

    std::vector<xnote::graph::Node>& nodes = model.getNodes();
    std::vector<xnote::graph::Edge>& edges = model.getEdges();
    std::unordered_map<std::string, std::size_t> index;
    const std::vector<xnote::graph::Category> categories = model.categories();

    for (std::size_t i = 0; i < nodes.size(); ++i)
        index.emplace(nodes[i].id, i);
    for (const xnote::graph::Edge& edge: edges) {
        ++nodes[index.at(edge.from)].weight;
        ++nodes[index.at(edge.to)].weight;
    }
    check_names(query.categories, categories, "categories");
    check_names(query.open, categories, "open");
    out.mode = mode;
    out.view = query.view;
    out.totalNodes = nodes.size();
    out.totalEdges = edges.size();

    // 1. the categories kept
    std::vector<bool> alive(nodes.size(), true);
    std::vector<int> dist(nodes.size(), 0);

    if (!query.categories.empty()) {
        const std::unordered_set<std::string> kept(query.categories.begin(), query.categories.end());

        for (std::size_t i = 0; i < nodes.size(); ++i)
            alive[i] = kept.contains(nodes[i].category);
    }
    // 2. around a node: the nodes at most `depth` edges away, whatever the kind of edge
    if (!query.around.empty()) {
        const auto start = index.find(query.around);
        std::vector<std::vector<std::size_t>> next(nodes.size());
        std::vector<int> reached(nodes.size(), -1);
        std::deque<std::size_t> queue;

        if (start == index.end() || !alive[start->second]) throw utils::exception::ErrorException(utils::exception::ExternalCode::GraphNodeNotFound, query.around.substr(0, 80));
        for (const xnote::graph::Edge& edge: edges) {
            const std::size_t from = index.at(edge.from);
            const std::size_t to = index.at(edge.to);

            if (!alive[from] || !alive[to]) continue;
            next[from].push_back(to);
            next[to].push_back(from);
        }
        reached[start->second] = 0;
        queue.push_back(start->second);
        while (!queue.empty()) {
            const std::size_t at = queue.front();

            queue.pop_front();
            if (reached[at] >= query.depth) continue;
            for (const std::size_t other: next[at]) {
                if (reached[other] >= 0) continue;
                reached[other] = reached[at] + 1;
                queue.push_back(other);
            }
        }
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            alive[i] = alive[i] && reached[i] >= 0;
            dist[i] = reached[i] < 0 ? 0 : reached[i];
        }
    }
    // 3. the view
    std::vector<xnote::graph::Node> shown;
    std::vector<xnote::graph::Edge> lines;

    if (query.view == xnote::graph::View::Nodes) {
        std::vector<std::size_t> kept;
        std::unordered_map<std::string, std::size_t> rank;

        for (std::size_t i = 0; i < categories.size(); ++i)
            rank.emplace(categories[i].category, i);
        for (std::size_t i = 0; i < nodes.size(); ++i)
            if (alive[i]) kept.push_back(i);
        if (kept.size() > query.limit) { // the nearest, then the most linked, then the category order, then the id
            std::sort(kept.begin(), kept.end(), [&](const std::size_t a, const std::size_t b) {
                const bool centreA = nodes[a].id == query.around;
                const bool centreB = nodes[b].id == query.around;

                if (centreA != centreB) return centreA;
                if (dist[a] != dist[b]) return dist[a] < dist[b];
                if (nodes[a].weight != nodes[b].weight) return nodes[a].weight > nodes[b].weight;
                if (rank.at(nodes[a].category) != rank.at(nodes[b].category)) return rank.at(nodes[a].category) < rank.at(nodes[b].category);
                return nodes[a].id < nodes[b].id;
            });
            kept.resize(query.limit);
            std::sort(kept.begin(), kept.end());
            out.truncated = true;
        }
        std::unordered_set<std::string> ids;

        for (const std::size_t i: kept) {
            ids.insert(nodes[i].id);
            shown.push_back(nodes[i]);
        }
        for (const xnote::graph::Edge& edge: edges)
            if (ids.contains(edge.from) && ids.contains(edge.to)) lines.push_back(edge);
    } else {
        const std::unordered_set<std::string> open(query.open.begin(), query.open.end());
        std::unordered_map<std::string, std::string> to; // node id -> node id in the answer
        std::map<std::string, std::size_t> groups; // category -> index in shown
        std::map<std::string, std::size_t> merged; // from + to + kind -> index in lines

        for (const xnote::graph::Category& category: categories) { // categories in their order
            for (std::size_t i = 0; i < nodes.size(); ++i) {
                if (!alive[i] || nodes[i].category != category.category) continue;
                if (open.contains(category.category)) {
                    to.emplace(nodes[i].id, nodes[i].id);
                    shown.push_back(nodes[i]);
                    continue;
                }
                const std::string id = "category:" + category.category;
                const auto found = groups.find(category.category);

                if (found == groups.end()) {
                    xnote::graph::Node group;

                    group.id = id;
                    group.category = category.category;
                    group.kind = "category";
                    group.layer = nodes[i].layer;
                    groups.emplace(category.category, shown.size());
                    shown.push_back(std::move(group));
                }
                xnote::graph::Node& group = shown[groups.at(category.category)];

                ++group.count;
                group.weight += nodes[i].weight;
                to.emplace(nodes[i].id, id);
            }
        }
        for (const xnote::graph::Edge& edge: edges) {
            const auto from = to.find(edge.from);
            const auto target = to.find(edge.to);

            if (from == to.end() || target == to.end() || from->second == target->second) continue;
            if (from->second == edge.from && target->second == edge.to) {
                lines.push_back(edge);
                continue;
            }
            const std::string key = from->second + '\x1f' + target->second + '\x1f' + edge.kind;
            const auto found = merged.find(key);

            if (found == merged.end()) {
                xnote::graph::Edge line;

                line.from = from->second;
                line.to = target->second;
                line.kind = edge.kind;
                line.weak = edge.weak;
                line.count = 1;
                merged.emplace(key, lines.size());
                lines.push_back(std::move(line));
            } else {
                ++lines[found->second].count;
                lines[found->second].weak = lines[found->second].weak && edge.weak;
            }
        }
        if (shown.size() > query.limit) {
            shown.resize(query.limit);
            out.truncated = true;
            std::unordered_set<std::string> ids;

            for (const xnote::graph::Node& node: shown)
                ids.insert(node.id);
            lines.erase(std::remove_if(lines.begin(), lines.end(), [&ids](const xnote::graph::Edge& edge) {return !ids.contains(edge.from) || !ids.contains(edge.to);}), lines.end());
        }
    }
    // 4. the edges: the strong ones first when they are cut
    if (lines.size() > xnote::graph::MAX_EDGES) {
        std::stable_sort(lines.begin(), lines.end(), [](const xnote::graph::Edge& a, const xnote::graph::Edge& b) {return !a.weak && b.weak;});
        lines.resize(xnote::graph::MAX_EDGES);
        out.truncated = true;
    }
    out.categories = categories;
    for (xnote::graph::Category& category: out.categories)
        for (const xnote::graph::Node& node: shown)
            if (node.kind != "category" && node.category == category.category) ++category.shown;
    out.nodes = std::move(shown);
    out.edges = std::move(lines);
    return out;
}
