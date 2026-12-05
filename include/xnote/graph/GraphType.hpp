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
##  @file GraphType.hpp
File Description:
##  Types of the graph: node, edge, category, query and the graph answered
\**************************************************************/
#ifndef GRAPHTYPE_H
    #define GRAPHTYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <cstdint> // std::uint8_t, std::uint64_t
    #include <cstddef> // std::size_t
    #include <string>  // std::string
    #include <vector>  // std::vector

namespace xnote::graph { // namespace start

//----------------------------------------------------------------//
/* ENUM */

enum class View: std::uint8_t {
    Nodes,      // every node
    Categories, // one node per category with its count ("categories only")
};

//----------------------------------------------------------------//
/* STRUCT */

// Limits of an answer
constexpr std::size_t DEFAULT_LIMIT = 2000; // nodes without ?limit=
constexpr std::size_t MAX_LIMIT = 5000;     // nodes at most
constexpr std::size_t MAX_EDGES = 20000;    // edges at most
constexpr std::size_t MAX_NAMES = 32;       // names in `categories` or `open`
constexpr int MAX_DEPTH = 3;                // depth around a node

struct Node {
    std::string id;       // unique in the graph: <kind>:<id> of a record, section:<folder>, tag:<tag>, category:<category>
    std::string category; // the group shown: legend, filter, "categories only"
    std::string kind;     // record kind (pages, media...) or virtual kind (section, tag, category)
    std::string refKind;  // record to open (empty: a virtual node)
    std::string refId;
    std::string label;    // JSON text: a string, or {"<lang>": text}; empty = null
    std::string info;     // JSON text of the extras of its category; empty = null
    int layer = 0;        // plane of the renderer: 0, 1 or 2
    std::uint64_t weight = 0; // edges touching it in the whole graph
    std::uint64_t count = 0;  // category node: nodes of the category
};

struct Edge {
    std::string from; // node ids
    std::string to;
    std::string kind; // link, section, tag, embed, relation, mention...
    bool weak = false; // membership edges: drawn light
    std::string label; // JSON text, empty = null
    std::uint64_t count = 0; // edges merged into it (categories view), 0 = one
};

struct Category {
    std::string category;
    int layer = 0;
    std::uint64_t count = 0; // nodes in the whole graph
    std::uint64_t shown = 0; // nodes of it in the answer (0 when filtered out or folded)
};

struct Query {
    xnote::graph::View view = xnote::graph::View::Nodes;
    std::vector<std::string> categories; // kept ones (empty: all)
    std::vector<std::string> open;       // categories view: shown as their nodes
    std::string around;                  // node id (empty: the whole graph)
    int depth = 1;
    bool depthGiven = false;
    std::size_t limit = xnote::graph::DEFAULT_LIMIT;
};

struct Graph {
    std::string mode; // notebook, profiler
    xnote::graph::View view = xnote::graph::View::Nodes;
    std::vector<xnote::graph::Node> nodes;
    std::vector<xnote::graph::Edge> edges;
    std::vector<xnote::graph::Category> categories;
    bool truncated = false;
    std::uint64_t totalNodes = 0; // of the whole graph
    std::uint64_t totalEdges = 0;
};

} // namespace end

#endif /* GRAPHTYPE_H */
