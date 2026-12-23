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
##  @file Model.hpp
File Description:
##  The graph being built: nodes and edges added by the providers, with the records of the source read once
\**************************************************************/
#ifndef MODEL_H
    #define MODEL_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>        // _hot, _cold, _nodiscard
    #include "IGraphSource.hpp"       // xnote::graph::IGraphSource
    #include "GraphType.hpp"          // xnote::graph::Node, Edge, Category
    #include <unordered_map>          // std::unordered_map
    #include <unordered_set>          // std::unordered_set
    #include <string_view>            // std::string_view
    #include <optional>               // std::optional
    #include <string>                 // std::string
    #include <vector>                 // std::vector
    #include <map>                    // std::map
    #include <set>                    // std::set

namespace xnote::graph { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// What the providers write to: nodes by id, edges without duplicates, and the lookups they share
class Model {
    private:
        const xnote::graph::IGraphSource& _source;
        std::vector<xnote::graph::Node> _nodes;
        std::unordered_map<std::string, std::size_t> _byId; // node id -> index in _nodes
        std::unordered_map<std::string, std::string> _byRef; // record (kind + unit separator + id) -> node id
        std::vector<xnote::graph::Edge> _edges;
        std::unordered_set<std::string> _seen; // edges already added
        mutable std::map<std::string, std::vector<xnote::storage::Record>> _records; // read once per kind
        mutable std::optional<std::vector<xnote::storage::Edge>> _stored;
        std::vector<std::string> _order; // categories in the order they are listed
        std::set<std::string> _done;     // kinds a provider already turned into nodes
        std::set<std::string> _missing;  // kinds whose unknown targets get a `missing` node

        // ------------ Function ---------- //
        /* tools */
        _hot _nodiscard static std::string key_(const std::string& kind, const std::string& id) {return kind + '\x1f' + id;};

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard const std::vector<xnote::storage::Record>& records(const std::string& kind) const; // live records of a kind
        _hot _nodiscard const std::vector<xnote::storage::Edge>& edges(void) const; // the edges table
        _hot bool add(xnote::graph::Node node); // false when the id exists; the record it names is found by nodeOf
        _hot void link(const std::string& from, const std::string& to, const std::string& kind, const bool weak); // both ends must exist, once per (from, to, kind)
        _hot _nodiscard xnote::graph::Node nodeFor(const xnote::storage::Record& record) const; // the node of a record by the generic rules of its kind (category = kind)
        _cold void expect(const std::vector<std::string>& categories); // the categories listed first, in this order

        /* getter */
        _hot _nodiscard std::string nodeOf(const std::string& kind, const std::string& id) const; // node id of a record, empty when it has none
        _hot _nodiscard std::vector<xnote::graph::Category> categories(void) const; // present ones, in order, count and layer

        // ------------ Function ---------- //
        _cold void markDone(const std::string& kind)     {this->_done.insert(kind);};
        _cold void allowMissing(const std::string& kind) {this->_missing.insert(kind);};

        /* getter */
        _hot _nodiscard bool isDone(const std::string& kind) const             {return this->_done.contains(kind);};
        _hot _nodiscard bool isMissingAllowed(const std::string& kind) const   {return this->_missing.contains(kind);};
        _hot _nodiscard inline std::vector<xnote::graph::Node>& getNodes(void) {return this->_nodes;};
        _hot _nodiscard inline std::vector<xnote::graph::Edge>& getEdges(void) {return this->_edges;};

        // ------------ Operator ---------- //
        Model& operator=(const Model& other) = delete;
        Model& operator=(Model&& other) = delete;

        // ---------- Constructor --------- //
        Model(const xnote::graph::IGraphSource& source): _source{source} { /* Nothing */ }; // the source outlives the model

        Model(const Model& other) = delete;
        Model(Model&& other) = delete;

        // ----------- Destructor --------- //
        ~Model() = default;
};

} // namespace end

#endif /* MODEL_H */
