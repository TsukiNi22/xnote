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
##  @file ProfilerRoutes.hpp

File Description:
##  Routes of the Profiler
\**************************************************************/

#ifndef PROFILERROUTES_H
    #define PROFILERROUTES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                 // _cold, _nodiscard
    #include "../../profiler/text/Request.hpp" // xnote::profiler::text::builtinSets
    #include "../../server/ServerType.hpp"     // xnote::server::Request, Response
    #include "../../server/Router.hpp"         // xnote::server::Router
    #include "HistoryTools.hpp"                // xnote::api::HistoryTools
    #include "../Api.hpp"                      // xnote::api::Api
    #include <string>                          // std::string

namespace xnote::api { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M7.md. Where the timeline goes, the ready answers, the one-page sheet and the text tool
class ProfilerRoutes {
    private:
        const xnote::api::Api& _api;

        // ---------- Pre-Function -------- //
        _cold _nodiscard xnote::server::Response goto_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response answer_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response sheet_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response text_(const xnote::server::Request& request) const;

        // ----------- Function ----------- //
        _cold _nodiscard static inline xnote::server::Response sets_(const xnote::server::Request&) {return data_(std::string(xnote::profiler::text::builtinSets()));};
        _cold _nodiscard static inline xnote::server::Response data_(const std::string& data)       {return xnote::api::HistoryTools::ok(200, "{\"data\":" + data + "}");};

    public:
        // ---------- Pre-Function -------- //
        _cold void install(xnote::server::Router& router); // adds the routes; the object must outlive the router

        // ------------ Operator ---------- //
        ProfilerRoutes& operator=(const ProfilerRoutes& other) = delete;
        ProfilerRoutes& operator=(ProfilerRoutes&& other) = delete;

        // ---------- Constructor --------- //
        ProfilerRoutes(const xnote::api::Api& api): _api{api} { /* Nothing */ }; // the api outlives the routes
        ProfilerRoutes(const ProfilerRoutes& other) = delete;
        ProfilerRoutes(ProfilerRoutes&& other) = delete;

        // ----------- Destructor --------- //
        ~ProfilerRoutes() = default;
};

} // namespace end
#endif /* PROFILERROUTES_H */
