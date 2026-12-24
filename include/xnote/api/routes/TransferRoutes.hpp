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
##  @file TransferRoutes.hpp

File Description:
##  Routes of export, import and migration
\**************************************************************/

#ifndef TRANSFERROUTES_H
    #define TRANSFERROUTES_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/server/ServerType.hpp"   // xnote::server::Request, Response
    #include "xnote/transfer/Export.hpp"     // xnote::transfer::Base
    #include "xnote/server/Router.hpp"       // xnote::server::Router
    #include "xnote/api/Api.hpp"             // xnote::api::Api
    #include <string>                        // std::string

namespace xnote::api { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M8.md. Export, import and migration between unlocked bases. Every body which may hold a passphrase
// or the content of a file is streamed into Request::secret; nothing is written in clear on the disk
class TransferRoutes {
    private:
        const xnote::api::Api& _api;

        // ---------- Pre-Function -------- //
        _cold _nodiscard xnote::transfer::Base base_(const std::string& id, const bool write) const; // ApiBaseNotFound, StorageReadOnly
        _cold _nodiscard xnote::server::Response export_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response inspect_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response import_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response plan_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response migrate_(const xnote::server::Request& request) const;

    public:
        // ---------- Pre-Function -------- //
        _cold void install(xnote::server::Router& router); // adds the routes; the object must outlive the router

        // ------------ Operator ---------- //
        TransferRoutes& operator=(const TransferRoutes& other) = delete;
        TransferRoutes& operator=(TransferRoutes&& other) = delete;

        // ---------- Constructor --------- //
        TransferRoutes(const xnote::api::Api& api): _api{api} { /* Nothing */ }; // the api outlives the routes

        TransferRoutes(const TransferRoutes& other) = delete;
        TransferRoutes(TransferRoutes&& other) = delete;

        // ----------- Destructor --------- //
        ~TransferRoutes() = default;
};

} // namespace end

#endif /* TRANSFERROUTES_H */
