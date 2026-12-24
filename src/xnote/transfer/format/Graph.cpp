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
##  @file Graph.cpp

File Description:
##  GraphML and GEXF of the profiler
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/format/Document.hpp"
#include "xnote/notebook/content/Page.hpp" // xnote::notebook::Page
#include "xnote/transfer/format/Text.hpp"  // xnote::transfer::format::text::title
#include <pugixml.hpp>                     // pugi::xml_document
#include <sstream>                         // std::ostringstream
#include <string>                          // std::string
#include <set>                             // std::set

using xnote::transfer::Dataset;
using xnote::transfer::File;
using xnote::storage::Record;
using xnote::notebook::Page;
namespace format = xnote::transfer::format;

namespace {
struct Edge {
    std::string id;
    std::string from;
    std::string to;
    std::string label;
};

// Only the relations between two exported entities: a graph reader refuses a dangling edge
std::vector<Edge> edges_of(const Dataset& dataset)
{
    std::set<std::string> nodes;
    std::vector<Edge> out;

    for (const Record& record: dataset.records)
        if (record.kind == "entities") nodes.insert(record.id);
    for (const Record& record: dataset.records) {
        if (record.kind != "relations") continue;
        Edge edge = {record.id, Page::string(record.data, "from"), Page::string(record.data, "to"), Page::string(record.data, "type")};

        if (nodes.contains(edge.from) && nodes.contains(edge.to)) out.push_back(std::move(edge));
    }
    return out;
}

File saved(const Dataset& dataset, const pugi::xml_document& document, const char* suffix)
{
    std::ostringstream out;

    document.save(out, "  ", pugi::format_default, pugi::encoding_utf8);
    return xnote::transfer::makeFile((dataset.name.empty() ? "xnote" : dataset.name) + suffix, out.str());
}
} // namespace

File format::graphml(const Dataset& dataset)
{
    pugi::xml_document document;
    pugi::xml_node root = document.append_child("graphml");

    root.append_attribute("xmlns") = "http://graphml.graphdrawing.org/xmlns";
    for (const char* name: {"label", "type"}) {
        pugi::xml_node key = root.append_child("key");

        key.append_attribute("id") = name;
        key.append_attribute("for") = "all";
        key.append_attribute("attr.name") = name;
        key.append_attribute("attr.type") = "string";
    }
    pugi::xml_node graph = root.append_child("graph");

    graph.append_attribute("edgedefault") = "directed";
    for (const Record& record: dataset.records) {
        if (record.kind != "entities") continue;
        pugi::xml_node node = graph.append_child("node");

        node.append_attribute("id") = record.id.c_str();
        pugi::xml_node label = node.append_child("data");

        label.append_attribute("key") = "label";
        label.text().set(format::text::title(record).c_str());
        pugi::xml_node type = node.append_child("data");

        type.append_attribute("key") = "type";
        type.text().set(Page::string(record.data, "type").c_str());
    }
    for (const Edge& edge: edges_of(dataset)) {
        pugi::xml_node node = graph.append_child("edge");

        node.append_attribute("id") = edge.id.c_str();
        node.append_attribute("source") = edge.from.c_str();
        node.append_attribute("target") = edge.to.c_str();
        pugi::xml_node label = node.append_child("data");

        label.append_attribute("key") = "label";
        label.text().set(edge.label.c_str());
    }
    return saved(dataset, document, ".graphml");
}

File format::gexf(const Dataset& dataset)
{
    pugi::xml_document document;
    pugi::xml_node root = document.append_child("gexf");

    root.append_attribute("xmlns") = "http://gexf.net/1.3";
    root.append_attribute("version") = "1.3";
    pugi::xml_node graph = root.append_child("graph");

    graph.append_attribute("defaultedgetype") = "directed";
    pugi::xml_node nodes = graph.append_child("nodes");

    for (const Record& record: dataset.records) {
        if (record.kind != "entities") continue;
        pugi::xml_node node = nodes.append_child("node");

        node.append_attribute("id") = record.id.c_str();
        node.append_attribute("label") = format::text::title(record).c_str();
    }
    pugi::xml_node list = graph.append_child("edges");

    for (const Edge& edge: edges_of(dataset)) {
        pugi::xml_node node = list.append_child("edge");

        node.append_attribute("id") = edge.id.c_str();
        node.append_attribute("source") = edge.from.c_str();
        node.append_attribute("target") = edge.to.c_str();
        node.append_attribute("label") = edge.label.c_str();
    }
    return saved(dataset, document, ".gexf");
}
