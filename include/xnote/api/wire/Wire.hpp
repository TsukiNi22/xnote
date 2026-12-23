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
##  @file Wire.hpp

File Description:
##  Wire shapes of the API (ARCHITECTURE section 6): record, list, change event, base item, session
\**************************************************************/

#ifndef WIRE_H
    #define WIRE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>                    // _cold, _hot, _nodiscard, _noreturn
    #include "../../storage/StorageType.hpp"      // xnote::storage::Record, Page, Change, Op
    #include "../../install/InstallType.hpp"      // xnote::install::BaseEntry
    #include "../ApiType.hpp"                     // xnote::api::BaseInfo, SessionInfo
    #include <string_view>                        // std::string_view
    #include <cstdint>                            // std::int64_t
    #include <string>                             // std::string
    #include <vector>                             // std::vector

namespace xnote::api { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class Wire {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static std::string_view opName(const xnote::storage::Op op); // create, update, delete, revert
        _hot _nodiscard static std::string iso(const std::int64_t ms); // unix time (ms) -> 2026-12-04T09:30:00.000Z
        _hot _nodiscard static std::string record(const xnote::storage::Record& record, const std::vector<std::string>& fields = {}); // {id, rev, created, updated, data}, data reduced to fields when given
        _hot _nodiscard static std::string list(const xnote::storage::Page& page, const std::vector<std::string>& fields = {}); // {data: [record], rev: change number, next: cursor | null}
        _hot _nodiscard static std::string change(const std::string_view base, const xnote::storage::Change& change); // {base, kind, id, op, rev, author}: data of the "change" event
        _hot _nodiscard static std::string base(const xnote::api::BaseInfo& info); // {id, alias, displayName, name, mode, kind, level, encrypted, sensitive, readOnly, owner, created, locked, open, refused}
        _hot _nodiscard static xnote::api::BaseInfo infoOf(const xnote::install::BaseEntry& entry); // the listing entry as a BaseInfo (open = not locked)
        _hot _nodiscard static std::string session(const xnote::api::SessionInfo& info); // {role, appRole, version, lang, route, readOnly, launchBase}

        /* request values */
        _hot _nodiscard static std::uint64_t number(const std::string& text, const char* what); // ApiBadRequest unless 1 to 18 digits
        _hot _nodiscard static std::string score(const double score); // 3 decimals at most, no trailing zero

        // ------------ Function ---------- //
        _cold _noreturn static inline void badRequest(const std::string& info) {throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, info);}; // ApiBadRequest

        // ------------ Operator ---------- //
        Wire& operator=(const Wire& other) = delete;
        Wire& operator=(Wire&& other) = delete;

        // ---------- Constructor --------- //
        Wire() = delete; // static helpers only

        Wire(const Wire& other) = delete;
        Wire(Wire&& other) = delete;

        // ----------- Destructor --------- //
        ~Wire() = default;
};

} // namespace end
#endif /* WIRE_H */
