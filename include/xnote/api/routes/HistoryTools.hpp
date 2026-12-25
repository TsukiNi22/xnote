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
##  @file HistoryTools.hpp
File Description:
##  Helpers of the graph, history and purge routes: the base of a request, waiting for the worker, parameters
\**************************************************************/
#ifndef HISTORYTOOLS_H
    #define HISTORYTOOLS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>                   // _hot, _cold, _nodiscard, ErrorException
    #include "../../storage/BaseWorker.hpp"      // xnote::storage::BaseWorker
    #include "../../server/ServerType.hpp"       // xnote::server::Request, Response
    #include "../IRecordStore.hpp"               // xnote::api::IRecordStore
    #include "../wire/Json.hpp"                  // xnote::api::Json
    #include "../ApiType.hpp"                    // xnote::api::BaseInfo
    #include "../Api.hpp"                        // xnote::api::Api
    #include <string_view>                       // std::string_view
    #include <cstdint>                           // std::uint64_t, std::int64_t
    #include <future>                            // std::future
    #include <chrono>                            // std::chrono::seconds
    #include <string>                            // std::string
    #include <vector>                            // std::vector

namespace xnote::api { // namespace start

//----------------------------------------------------------------//
/* STRUCT */

// The unlocked base a request names
struct Target {
    xnote::api::BaseInfo info;
    xnote::api::IRecordStore* store = nullptr;
    xnote::storage::BaseWorker* worker = nullptr;
};

//----------------------------------------------------------------//
/* CLASS */

class HistoryTools {
    public:
        // ---------- Pre-Function -------- //
        /* base */
        _hot _nodiscard static xnote::api::Target opened(const xnote::api::Api& api, const xnote::server::Request& request, const bool write); // info and store only (no worker): ApiBaseNotFound (unknown or locked), StorageReadOnly
        _hot _nodiscard static xnote::api::Target target(const xnote::api::Api& api, const xnote::server::Request& request, const bool write); // opened() plus the worker of the base, ServerNotFound for a store without one
        _hot _nodiscard static std::string mode(const xnote::api::Target& target); // notebook, profiler, vault

        /* parameters */
        _hot _nodiscard static std::string query(const xnote::server::Request& request, const std::string& key); // empty when missing
        _hot _nodiscard static std::uint64_t number(const std::string& text, const char* what); // digits only, 18 at most
        _hot _nodiscard static std::uint64_t ifMatch(const xnote::server::Request& request); // ApiPreconditionRequired
        _hot _nodiscard static std::string author(const xnote::api::Json* body, const xnote::server::Request& request); // "user" when none
        _hot _nodiscard static std::vector<std::string> csv(const std::string& text, const std::size_t max, const char* what); // names between commas, empty ones dropped
        _hot static void checkKind(const std::string& kind); // StorageInvalidKind: bad characters, or a name of a route (graph, trash, purge, settings...)
        _hot static void checkId(const std::string& id); // StorageInvalidId
        _cold _nodiscard static std::int64_t parseIso(const std::string& text); // 2026-11-01T00:00:00.000Z or a date: unix ms, ApiBadRequest

        /* answers */
        _hot _nodiscard static xnote::server::Response ok(const int status, const std::string& body);
        _cold _nodiscard static xnote::server::Response conflict(const xnote::api::IRecordStore& store, const std::string& kind, const std::string& id, const utils::exception::IException& e); // 409 with the current revision

        // ------------ Function ---------- //
        /* worker */
        template<typename R>
        _hot static R wait(std::future<R> result) // ApiTimeout after 15 s
        {
            if (result.wait_for(std::chrono::seconds(15)) != std::future_status::ready) _unlikely
                throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiTimeout, "no answer of the base worker");
            return result.get();
        };
        _cold _noreturn static inline void badRequest(const std::string& detail)             {throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, detail);}; // ApiBadRequest
        _hot _nodiscard static inline bool isConflict(const utils::exception::IException& e) {return e.getCode() == static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::StorageConflict);};

        // ------------ Operator ---------- //
        HistoryTools& operator=(const HistoryTools& other) = delete;
        HistoryTools& operator=(HistoryTools&& other) = delete;

        // ---------- Constructor --------- //
        HistoryTools() = delete; // static helpers only
};

} // namespace end

#endif /* HISTORYTOOLS_H */
