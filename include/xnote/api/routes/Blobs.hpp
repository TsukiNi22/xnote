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
##  @file Blobs.hpp

File Description:
##  Blob routes: upload, ranged download, info, delete
\**************************************************************/

#ifndef BLOBS_H
    #define BLOBS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                         // _hot, _cold, _nodiscard
    #include "../../storage/blobs/BlobService.hpp"     // xnote::storage::blobs::BlobService
    #include "../../server/ServerType.hpp"             // xnote::server::Request, Response
    #include <functional>                              // std::function
    #include <utility>                                 // std::move

namespace xnote::api { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// docs/dev/api/M4-4B.md. The Api resolves {b} (ApiBaseNotFound, ApiBaseLocked, StorageReadOnly for a write) and hands the
// service of that base; the exceptions go through the usual guard_ (api/Errors). The bodies of upload and download are
// streamed: they need the server hooks of that page (Request::stream, Response::source), added in phase 2
class Blobs {
    private:
        std::function<xnote::storage::blobs::BlobService&(const xnote::server::Request& request, const bool write)> _resolve;
        std::function<bool(const xnote::server::Request& request)> _sensitive; // level above 0: no-store and no ETag

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard xnote::server::Response upload(const xnote::server::Request& request) const; // POST /b/{b}/blobs
        _hot _nodiscard xnote::server::Response download(const xnote::server::Request& request) const; // GET /b/{b}/blobs/{id}: 200, 206, 304, 416
        _hot _nodiscard xnote::server::Response info(const xnote::server::Request& request) const; // GET /b/{b}/blobs/{id}/info
        _hot _nodiscard xnote::server::Response remove(const xnote::server::Request& request) const; // DELETE /b/{b}/blobs/{id}
        _hot _nodiscard xnote::server::Response usage(const xnote::server::Request& request) const; // GET /b/{b}/blobs/usage: {count, bytes, duress} of the rows of this region

        // ------------ Operator ---------- //
        Blobs& operator=(const Blobs& other) = delete;
        Blobs& operator=(Blobs&& other) = delete;

        // ---------- Constructor --------- //
        Blobs(std::function<xnote::storage::blobs::BlobService&(const xnote::server::Request&, const bool)> resolve, std::function<bool(const xnote::server::Request&)> sensitive): _resolve{std::move(resolve)}, _sensitive{std::move(sensitive)} { /* Nothing */ };
        Blobs(const Blobs& other) = delete;
        Blobs(Blobs&& other) = delete;

        // ----------- Destructor --------- //
        ~Blobs() = default;
};

} // namespace end
#endif /* BLOBS_H */
