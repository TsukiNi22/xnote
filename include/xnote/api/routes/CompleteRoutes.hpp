/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 07/12/2026 by @author Tsukini

File Name:
##  @file CompleteRoutes.hpp

File Description:
##  Completion, related items, classification, palette recents and cross-base search routes
\**************************************************************/

#ifndef COMPLETEROUTES_H
    #define COMPLETEROUTES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                        // _cold, _hot, _nodiscard
    #include "../../search/complete/Recents.hpp"      // xnote::search::complete::Recents
    #include "../../server/ServerType.hpp"            // xnote::server::Request, Response
    #include "../../server/Router.hpp"                // xnote::server::Router
    #include "../Api.hpp"                             // xnote::api::Api
    #include <string>                                 // std::string

namespace xnote::api { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M5-5B.md
class CompleteRoutes {
    private:
        const xnote::api::Api& _api;
        mutable xnote::search::complete::Recents _recents;

        // ---------- Pre-Function -------- //
        _hot _nodiscard xnote::server::Response complete_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response related_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response classify_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response getRecents_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response putRecents_(const xnote::server::Request& request) const;
        _hot _nodiscard xnote::server::Response searchAll_(const xnote::server::Request& request) const;

    public:
        // ---------- Pre-Function -------- //
        _cold void install(xnote::server::Router& router); // adds the routes; the object must outlive the router

        // ------------ Function ---------- //
        _cold inline void forget(const std::string& base) {this->_recents.forget(base);}; // the base was locked
        _cold inline void clear(void)                     {this->_recents.clear();}; // panic, wipe

        // ------------ Operator ---------- //
        CompleteRoutes& operator=(const CompleteRoutes& other) = delete;
        CompleteRoutes& operator=(CompleteRoutes&& other) = delete;

        // ---------- Constructor --------- //
        CompleteRoutes(const xnote::api::Api& api): _api{api} { /* Nothing */ }; // the api outlives the routes
        CompleteRoutes(const CompleteRoutes& other) = delete;
        CompleteRoutes(CompleteRoutes&& other) = delete;

        // ----------- Destructor --------- //
        ~CompleteRoutes() = default;
};

} // namespace end

#endif /* COMPLETEROUTES_H */
