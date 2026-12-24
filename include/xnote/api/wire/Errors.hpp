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
##  @file Errors.hpp

File Description:
##  Error answers of the API: libutils exception to HTTP status, wire code and body
\**************************************************************/

#ifndef ERRORS_H
    #define ERRORS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>                 // _cold, _nodiscard, utils::exception::IException
    #include "../../server/ServerType.hpp"     // xnote::server::Response
    #include <string_view>                     // std::string_view
    #include <string>                          // std::string

namespace xnote::api { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct Failure {
    int status = 500;
    std::string code = "server.internal"; // module.snake_case_name, ex: storage.conflict
    std::string message;
    std::string info; // JSON text, empty = null
};

//----------------------------------------------------------------//
/* CLASS */

// The wire codes follow the exception codes of cmake/config/exceptions/*.json: StorageConflict is sent as storage.conflict
class Errors {
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static xnote::api::Failure describe(const utils::exception::IException& e); // 5xx: no detail (nothing internal leaves the process)
        _cold _nodiscard static xnote::server::Response response(const int status, const std::string_view code, const std::string_view message, const std::string_view infoJson = {});
        _cold _nodiscard static xnote::server::Response missingRight(const xnote::server::Right right); // 403 of a paired device, says where to allow it
        _cold _nodiscard static xnote::server::Response protectionHostOnly(void); // 403: a paired device never lowers the protection of a base
        _cold _nodiscard static xnote::server::Response fromCurrent(void); // inside a catch block: libutils exception, std::exception or anything

        // ------------ Function ---------- //
        /* response */
        _cold _nodiscard static inline xnote::server::Response response(const xnote::api::Failure& failure) {return xnote::api::Errors::response(failure.status, failure.code, failure.message, failure.info);};

        // ------------ Operator ---------- //
        Errors& operator=(const Errors& other) = delete;
        Errors& operator=(Errors&& other) = delete;

        // ---------- Constructor --------- //
        Errors() = delete; // static helpers only

        Errors(const Errors& other) = delete;
        Errors(Errors&& other) = delete;

        // ----------- Destructor --------- //
        ~Errors() = default;
};

} // namespace end
#endif /* ERRORS_H */
