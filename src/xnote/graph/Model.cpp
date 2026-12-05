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
##  @file Model.cpp
File Description:
##  The graph being built: nodes, edges and the shared lookups of the providers
\**************************************************************/
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/graph/GraphType.hpp"
#include "xnote/graph/Label.hpp"
#include "xnote/graph/Model.hpp"
#include <algorithm>
#include <utility>
#include <string>
#include <vector>

/* ------------------------------- reads ------------------------------- */

const std::vector<xnote::storage::Record>& xnote::graph::Model::records(const std::string& kind) const
{
    const auto found = this->_records.find(kind);

    if (found != this->_records.end()) return found->second;
    return this->_records.emplace(kind, this->_source.records(kind)).first->second;
}

const std::vector<xnote::storage::Edge>& xnote::graph::Model::edges(void) const
{
    if (!this->_stored) this->_stored = this->_source.edges();
    return *this->_stored;
}

std::string xnote::graph::Model::nodeOf(const std::string& kind, const std::string& id) const
{
    const auto found = this->_byRef.find(xnote::graph::Model::key_(kind, id));

    return found == this->_byRef.end() ? std::string() : found->second;
}

/* ------------------------------- writes ------------------------------- */

bool xnote::graph::Model::add(xnote::graph::Node node)
{
    if (this->_byId.contains(node.id)) return false;
    if (!node.refKind.empty()) this->_byRef.emplace(xnote::graph::Model::key_(node.refKind, node.refId), node.id);
    this->_byId.emplace(node.id, this->_nodes.size());
    this->_nodes.push_back(std::move(node));
    return true;
}

void xnote::graph::Model::link(const std::string& from, const std::string& to, const std::string& kind, const bool weak)
{
    xnote::graph::Edge edge;

    if (from == to || !this->_byId.contains(from) || !this->_byId.contains(to)) return;
    if (!this->_seen.insert(from + '\x1f' + to + '\x1f' + kind).second) return;
    edge.from = from;
    edge.to = to;
    edge.kind = kind;
    edge.weak = weak;
    this->_edges.push_back(std::move(edge));
}

xnote::graph::Node xnote::graph::Model::nodeFor(const xnote::storage::Record& record) const
{
    xnote::graph::Node node;

    node.id = record.kind + ":" + record.id;
    node.category = record.kind;
    node.kind = record.kind;
    node.refKind = record.kind;
    node.refId = record.id;
    node.label = xnote::graph::Label::of(record.data, record.id);
    if (record.kind == "journal") {
        node.label = xnote::graph::Label::quote(record.id);
        node.info = "{\"date\":" + xnote::graph::Label::quote(record.id) + "}";
    } else if (record.kind == "media") {
        node.layer = 2;
        node.info = "{\"type\":" + xnote::graph::Label::quote(xnote::graph::Label::text(record.data, "type")) + "}";
    }
    return node;
}

void xnote::graph::Model::expect(const std::vector<std::string>& categories)
{
    for (const std::string& category: categories)
        if (std::find(this->_order.begin(), this->_order.end(), category) == this->_order.end()) this->_order.push_back(category);
}

std::vector<xnote::graph::Category> xnote::graph::Model::categories(void) const
{
    std::vector<xnote::graph::Category> out;
    std::vector<std::string> order = this->_order;

    for (const xnote::graph::Node& node: this->_nodes)
        if (std::find(order.begin(), order.end(), node.category) == order.end()) order.push_back(node.category);
    for (const std::string& name: order) {
        xnote::graph::Category category;

        category.category = name;
        for (const xnote::graph::Node& node: this->_nodes) {
            if (node.category != name) continue;
            if (category.count++ == 0) category.layer = node.layer;
        }
        if (category.count > 0) out.push_back(std::move(category));
    }
    return out;
}
