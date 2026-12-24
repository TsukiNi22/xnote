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
##  @file VaultRoutes.hpp

File Description:
##  Routes of the Vault: reveal, TOTP, audit, generator
\**************************************************************/

#ifndef VAULTROUTES_H
    #define VAULTROUTES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _nodiscard
    #include "../../storage/StorageType.hpp" // xnote::storage::Record
    #include "../../vault/entry/Entry.hpp"   // xnote::vault::entry
    #include "../../server/ServerType.hpp"   // xnote::server::Request, Response
    #include "../../server/Router.hpp"       // xnote::server::Router
    #include "../Api.hpp"                    // xnote::api::Api
    #include <string_view>                   // std::string_view
    #include <string>                        // std::string

namespace xnote::api { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M6.md. The secrets of an entry (reveal, TOTP code), the health audit and the generator; every
// answer is no-store
class VaultRoutes {
    private:
        const xnote::api::Api& _api;

        // ---------- Pre-Function -------- //
        _cold _nodiscard xnote::server::Response reveal_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response totp_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response audit_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response generate_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response hash_(const xnote::server::Request& request) const;

    public:
        // ---------- Pre-Function -------- //
        _cold void install(xnote::server::Router& router); // adds the routes; the object must outlive the router
        /* what the generic record routes do on a base of this mode: nothing outside the entries of a Vault */
        _hot _nodiscard static xnote::storage::Record shown(const std::string_view mode, xnote::storage::Record record); // secrets masked
        // ----------- Function ----------- //
        _cold _nodiscard static inline std::string shownData(const std::string_view mode, const std::string_view kind, const std::string& data)                                   {return xnote::vault::entry::applies(mode, kind) ? xnote::vault::entry::redact(data) : data;}; // the same on the data of a revision
        _cold _nodiscard static inline std::string stored(const std::string_view mode, const std::string_view kind, const std::string_view previous, const std::string& incoming) {return xnote::vault::entry::applies(mode, kind) ? xnote::vault::entry::merge(previous, incoming) : incoming;}; // checked, masked secrets taken back from previous

        // ------------ Operator ---------- //
        VaultRoutes& operator=(const VaultRoutes& other) = delete;
        VaultRoutes& operator=(VaultRoutes&& other) = delete;

        // ---------- Constructor --------- //
        VaultRoutes(const xnote::api::Api& api): _api{api} { /* Nothing */ }; // the api outlives the routes

        VaultRoutes(const VaultRoutes& other) = delete;
        VaultRoutes(VaultRoutes&& other) = delete;

        // ----------- Destructor --------- //
        ~VaultRoutes() = default;
};

} // namespace end

#endif /* VAULTROUTES_H */
