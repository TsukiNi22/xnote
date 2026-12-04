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
    #include <string>          // std::string
    #include <vector>          // std::vector
    #include <tuple>           // std::tuple

namespace xnote::server { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class Router {
    private:
        std::vector<std::tuple<xnote::server::Method, std::string, xnote::server::Handler>> _routes; // <method, pattern, handler>, pattern ex: /api/v1/b/{b}/{kind}/{id}

    public:
        // ---------- Pre-Function -------- //
        _cold void add(const xnote::server::Method method, const std::string& pattern, xnote::server::Handler handler); // a {name} part matches one path segment
        _hot _nodiscard xnote::server::Response dispatch(xnote::server::Request& request) const; // fills request.params, 404 or 405 when no route matches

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
