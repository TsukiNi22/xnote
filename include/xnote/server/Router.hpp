/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file Router.hpp

File Description:
##  Routes of the server: method + pattern with {name} parts -> handler
\**************************************************************/

#ifndef ROUTER_H
    #define ROUTER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include "ServerType.hpp"  // xnote::server::Method, Request, Response, Handler
    #include <functional>      // std::function
    #include <string_view>     // std::string_view
    #include <utility>         // std::move
    #include <cstddef>         // std::size_t
    #include <string>          // std::string
    #include <vector>          // std::vector

namespace xnote::server { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct Route {
    xnote::server::Method method = xnote::server::Method::Get;
    std::vector<std::string> parts; // segments of the pattern, a {name} part is kept with its braces
    std::size_t literals = 0; // segments that are not {name}: the route with the most wins
    xnote::server::Handler handler;
};

//----------------------------------------------------------------//
/* TYPEDEF */

// Runs around the handler of a matched route (params filled): it calls it, and may change its answer
using Around = std::function<xnote::server::Response(const xnote::server::Request& request, const xnote::server::Handler& handler)>;

//----------------------------------------------------------------//
/* CLASS */

// Routes are added before the server starts; dispatch only reads them
class Router {
    private:
        std::vector<xnote::server::Route> _routes;
        xnote::server::Around _around; // empty: the handler alone

    public:
        // ---------- Pre-Function -------- //
        _cold void add(const xnote::server::Method method, const std::string& pattern, xnote::server::Handler handler); // ServerInvalidPattern; a {name} part matches one segment
        _hot _nodiscard xnote::server::Response dispatch(xnote::server::Request& request) const; // fills request.params; 404 server.not_found, 405 server.method_not_allowed (with Allow); ApiBadRequest on a bad % escape
        _hot _nodiscard static std::string decode(const std::string_view segment); // %XX decoded (ApiBadRequest on a bad escape or a NUL)

        // ------------ Function ---------- //
        /* setter */
        _cold inline void setAround(xnote::server::Around around) {this->_around = std::move(around);}; // before the server starts

        // ------------ Operator ---------- //
        Router& operator=(const Router& other) = delete;
        Router& operator=(Router&& other) = delete;

        // ---------- Constructor --------- //
        Router() = default;
        Router(const Router& other) = delete;
        Router(Router&& other) = delete;

        // ----------- Destructor --------- //
        ~Router() = default;
};

} // namespace end
#endif /* ROUTER_H */
