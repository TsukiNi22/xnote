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
##  @file EdgeProvider.cpp
File Description:
##  The edges table as graph edges, with the nodes the other kinds need
\**************************************************************/
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/graph/EdgeProvider.hpp"
#include "xnote/graph/GraphType.hpp"
#include "xnote/graph/Label.hpp"
#include <utility>
#include <string>
#include <vector>
#include <set>

void xnote::graph::EdgeProvider::provide(xnote::graph::Model& model) const
{
    std::set<std::pair<std::string, std::string>> needed; // records of kinds without a provider that an edge touches
    const std::vector<xnote::storage::Edge>& edges = model.edges();

    for (const xnote::storage::Edge& edge: edges) {
        if (!model.isDone(edge.from.kind)) needed.emplace(edge.from.kind, edge.from.id);
        if (!model.isDone(edge.to.kind)) needed.emplace(edge.to.kind, edge.to.id);
    }
    std::set<std::string> kinds;

    for (const std::pair<std::string, std::string>& end: needed)
        kinds.insert(end.first);
    for (const std::string& kind: kinds) {
        for (const xnote::storage::Record& record: model.records(kind))
            if (needed.contains({kind, record.id})) (void)model.add(model.nodeFor(record));
    }
    for (const xnote::storage::Edge& edge: edges) {
        const std::string from = model.nodeOf(edge.from.kind, edge.from.id);
        std::string to = model.nodeOf(edge.to.kind, edge.to.id);

        if (from.empty()) continue;
        if (to.empty() && model.isMissingAllowed(edge.to.kind)) { // a link to a page nobody wrote yet
            xnote::graph::Node node;

            node.id = edge.to.kind + ":" + edge.to.id;
            node.category = "missing";
            node.kind = edge.to.kind;
            node.refKind = edge.to.kind;
            node.refId = edge.to.id;
            node.label = xnote::graph::Label::quote(edge.to.id);
            (void)model.add(node);
            to = node.id;
        }
        if (!to.empty()) model.link(from, to, edge.kind, false);
    }
}
