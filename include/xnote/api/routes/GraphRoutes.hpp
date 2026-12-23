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
##  @file GraphRoutes.hpp
File Description:
##  GET /b/{b}/graph: the shared graph of a base (nodes, edges, categories with counts)
\**************************************************************/
#ifndef GRAPHROUTES_H
    #define GRAPHROUTES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>             // _cold, _nodiscard
    #include "../../server/ServerType.hpp" // xnote::server::Request, Response
    #include "../../server/Router.hpp"     // xnote::server::Router
    #include "../Api.hpp"                  // xnote::api::Api

namespace xnote::api { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M4-4D.md section 1. Built on the base worker from the live records and the edges table
class GraphRoutes {
    private:
        const xnote::api::Api& _api;

        // ---------- Pre-Function -------- //
        _cold _nodiscard xnote::server::Response get_(const xnote::server::Request& request) const;

    public:
        // ---------- Pre-Function -------- //
        _cold void install(xnote::server::Router& router); // adds the route; the object must outlive the router

        // ------------ Operator ---------- //
        GraphRoutes& operator=(const GraphRoutes& other) = delete;
        GraphRoutes& operator=(GraphRoutes&& other) = delete;

        // ---------- Constructor --------- //
        GraphRoutes(const xnote::api::Api& api): _api{api} { /* Nothing */ }; // the api outlives the routes

        GraphRoutes(const GraphRoutes& other) = delete;
        GraphRoutes(GraphRoutes&& other) = delete;

        // ----------- Destructor --------- //
        ~GraphRoutes() = default;
};

} // namespace end

#endif /* GRAPHROUTES_H */
