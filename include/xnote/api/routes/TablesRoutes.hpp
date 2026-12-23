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
##  @file TablesRoutes.hpp

File Description:
##  Routes of the tables: the query of the rows and the column changes
\**************************************************************/

#ifndef TABLESROUTES_H
    #define TABLESROUTES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>             // _cold, _nodiscard
    #include "../../server/ServerType.hpp" // xnote::server::Request, Response
    #include "../../server/Router.hpp"     // xnote::server::Router
    #include "../Api.hpp"                  // xnote::api::Api, Publisher

namespace xnote::api { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M4-4C.md sections 5 and 6. The query of the rows of a table and its column routes, on the base worker
class TablesRoutes {
    private:
        const xnote::api::Api& _api;
        xnote::api::Publisher _publisher;

        // ---------- Pre-Function -------- //
        _cold _nodiscard xnote::server::Response rows_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response type_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response removeColumn_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response options_(const xnote::server::Request& request) const;

    public:
        // ---------- Pre-Function -------- //
        _cold void install(xnote::server::Router& router); // adds the routes; the object must outlive the router

        // ------------ Function ---------- //
        _cold inline void setPublisher(xnote::api::Publisher publisher) {this->_publisher = std::move(publisher);}; // the `table` events, before the first request

        // ------------ Operator ---------- //
        TablesRoutes& operator=(const TablesRoutes& other) = delete;
        TablesRoutes& operator=(TablesRoutes&& other) = delete;

        // ---------- Constructor --------- //
        TablesRoutes(const xnote::api::Api& api): _api{api} { /* Nothing */ }; // the api outlives the routes

        TablesRoutes(const TablesRoutes& other) = delete;
        TablesRoutes(TablesRoutes&& other) = delete;

        // ----------- Destructor --------- //
        ~TablesRoutes() = default;
};

} // namespace end

#endif /* TABLESROUTES_H */
