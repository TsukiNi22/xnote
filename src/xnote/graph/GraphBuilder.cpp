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

// The nodes and lines of an answer, before its edges are cut
struct Selection {
    std::vector<xnote::graph::Node> shown;
    std::vector<xnote::graph::Edge> lines;
    bool truncated = false; // over the limit of nodes
};

// The place of every node by its id, and its weight: the number of edge ends on it
std::unordered_map<std::string, std::size_t> weigh_nodes(std::vector<xnote::graph::Node>& nodes, const std::vector<xnote::graph::Edge>& edges)
{
    std::unordered_map<std::string, std::size_t> index;

    for (std::size_t i = 0; i < nodes.size(); ++i)
        index.emplace(nodes[i].id, i);
    for (const xnote::graph::Edge& edge: edges) {
        ++nodes[index.at(edge.from)].weight;
        ++nodes[index.at(edge.to)].weight;
    }
    return index;
}

// The nodes of the asked categories stay alive (none asked: all)
void keep_categories(const std::vector<xnote::graph::Node>& nodes, const std::vector<std::string>& categories, std::vector<bool>& alive)
{
    if (categories.empty()) return;

    const std::unordered_set<std::string> kept(categories.begin(), categories.end());

    for (std::size_t i = 0; i < nodes.size(); ++i)
        alive[i] = kept.contains(nodes[i].category);
}

// The number of edges from the start to every node, through the alive ones: -1 when over `depth` or not linked
std::vector<int> reach_from(const std::size_t start, const std::vector<xnote::graph::Edge>& edges, const std::unordered_map<std::string, std::size_t>& index, const std::vector<bool>& alive, const int depth)
{
    std::vector<std::vector<std::size_t>> next(alive.size());
    std::vector<int> reached(alive.size(), -1);
    std::deque<std::size_t> queue;

    for (const xnote::graph::Edge& edge: edges) {
        const std::size_t from = index.at(edge.from);
        const std::size_t to = index.at(edge.to);

        if (!alive[from] || !alive[to]) continue;
        next[from].push_back(to);
        next[to].push_back(from);
    }
    reached[start] = 0;
    queue.push_back(start);
    while (!queue.empty()) {
        const std::size_t at = queue.front();

        queue.pop_front();
        if (reached[at] >= depth) continue;
        for (const std::size_t other: next[at]) {
            if (reached[other] >= 0) continue;
            reached[other] = reached[at] + 1;
            queue.push_back(other);
        }
    }
    return reached;
}

// Around a node: only the nodes at most `depth` edges away stay alive, whatever the kind of edge
void keep_around(const xnote::graph::Query& query, const std::vector<xnote::graph::Edge>& edges, const std::unordered_map<std::string, std::size_t>& index, std::vector<bool>& alive, std::vector<int>& dist)
{
    if (query.around.empty()) return;

    const auto start = index.find(query.around);

    if (start == index.end() || !alive[start->second]) throw utils::exception::ErrorException(utils::exception::ExternalCode::GraphNodeNotFound, query.around.substr(0, 80));

    const std::vector<int> reached = reach_from(start->second, edges, index, alive, query.depth);

    for (std::size_t i = 0; i < alive.size(); ++i) {
        alive[i] = alive[i] && reached[i] >= 0;
        dist[i] = reached[i] < 0 ? 0 : reached[i];
    }
}

// The nodes view: the alive nodes, cut to the limit, and the edges between them
Selection select_nodes(const xnote::graph::Query& query, const std::vector<xnote::graph::Node>& nodes, const std::vector<xnote::graph::Edge>& edges, const std::vector<xnote::graph::Category>& categories, const std::vector<bool>& alive, const std::vector<int>& dist)
{
    Selection selection;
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
        selection.truncated = true;
    }
    std::unordered_set<std::string> ids;

    for (const std::size_t i: kept) {
        ids.insert(nodes[i].id);
        selection.shown.push_back(nodes[i]);
    }
    for (const xnote::graph::Edge& edge: edges)
        if (ids.contains(edge.from) && ids.contains(edge.to)) selection.lines.push_back(edge);
    return selection;
}

// One node per closed category, the nodes of the open ones; `to` gets node id -> node id in the answer
std::vector<xnote::graph::Node> group_nodes(const std::vector<std::string>& openNames, const std::vector<xnote::graph::Node>& nodes, const std::vector<xnote::graph::Category>& categories, const std::vector<bool>& alive, std::unordered_map<std::string, std::string>& to)
{
    const std::unordered_set<std::string> open(openNames.begin(), openNames.end());
    std::map<std::string, std::size_t> groups; // category -> index in shown
    std::vector<xnote::graph::Node> shown;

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
    return shown;
}

// The edges between the nodes of the answer: the ones that moved onto a category are merged by ends and kind
std::vector<xnote::graph::Edge> merge_edges(const std::vector<xnote::graph::Edge>& edges, const std::unordered_map<std::string, std::string>& to)
{
    std::map<std::string, std::size_t> merged; // from + to + kind -> index in lines
    std::vector<xnote::graph::Edge> lines;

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
    return lines;
}

// The categories view, cut to the limit: an edge of a cut node goes with it
Selection select_categories(const xnote::graph::Query& query, const std::vector<xnote::graph::Node>& nodes, const std::vector<xnote::graph::Edge>& edges, const std::vector<xnote::graph::Category>& categories, const std::vector<bool>& alive)
{
    Selection selection;
    std::unordered_map<std::string, std::string> to; // node id -> node id in the answer

    selection.shown = group_nodes(query.open, nodes, categories, alive, to);
    selection.lines = merge_edges(edges, to);
    if (selection.shown.size() > query.limit) {
        std::unordered_set<std::string> ids;

        selection.shown.resize(query.limit);
        selection.truncated = true;
        for (const xnote::graph::Node& node: selection.shown)
            ids.insert(node.id);
        selection.lines.erase(std::remove_if(selection.lines.begin(), selection.lines.end(), [&ids](const xnote::graph::Edge& edge) {return !ids.contains(edge.from) || !ids.contains(edge.to);}), selection.lines.end());
    }
    return selection;
}

// Each category of the answer with the number of its nodes that are shown as themselves
std::vector<xnote::graph::Category> count_shown(std::vector<xnote::graph::Category> categories, const std::vector<xnote::graph::Node>& shown)
{
    for (xnote::graph::Category& category: categories)
        for (const xnote::graph::Node& node: shown)
            if (node.kind != "category" && node.category == category.category) ++category.shown;
    return categories;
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
    const std::vector<xnote::graph::Category> categories = model.categories();
    const std::unordered_map<std::string, std::size_t> index = weigh_nodes(nodes, edges);

    check_names(query.categories, categories, "categories");
    check_names(query.open, categories, "open");
    out.mode = mode;
    out.view = query.view;
    out.totalNodes = nodes.size();
    out.totalEdges = edges.size();

    // 1. the categories kept
    std::vector<bool> alive(nodes.size(), true);
    std::vector<int> dist(nodes.size(), 0);

    keep_categories(nodes, query.categories, alive);
    // 2. around a node
    keep_around(query, edges, index, alive, dist);
    // 3. the view
    Selection selection = query.view == xnote::graph::View::Nodes
        ? select_nodes(query, nodes, edges, categories, alive, dist)
        : select_categories(query, nodes, edges, categories, alive);

    out.truncated = selection.truncated;
    // 4. the edges: the strong ones first when they are cut
    if (selection.lines.size() > xnote::graph::MAX_EDGES) {
        std::stable_sort(selection.lines.begin(), selection.lines.end(), [](const xnote::graph::Edge& a, const xnote::graph::Edge& b) {return !a.weak && b.weak;});
        selection.lines.resize(xnote::graph::MAX_EDGES);
        out.truncated = true;
    }
    out.categories = count_shown(categories, selection.shown);
    out.nodes = std::move(selection.shown);
    out.edges = std::move(selection.lines);
    return out;
}
