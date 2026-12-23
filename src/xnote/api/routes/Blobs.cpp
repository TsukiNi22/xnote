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
##  @file Blobs.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/Sniff.hpp"
#include "xnote/api/routes/Blobs.hpp"
#include "xnote/api/wire/Json.hpp"
#include "xnote/api/wire/Wire.hpp"
#include <string_view>
#include <charconv>
#include <cstdint>
#include <memory>
#include <string>

namespace {

using utils::exception::ExternalCode;

[[noreturn]] void bad(const std::string_view why)
{
    throw utils::exception::ErrorException(ExternalCode::ApiBadRequest, std::string(why));
}

std::string header(const xnote::server::Request& request, const std::string& name)
{
    const auto it = request.headers.find(name);

    return it == request.headers.end() ? std::string() : it->second;
}

std::string blob_json(const xnote::storage::blobs::Blob& blob)
{
    return "{\"id\":" + xnote::api::Json::escape(blob.id) + ",\"size\":" + std::to_string(blob.size) + ",\"mime\":" + xnote::api::Json::escape(blob.mime) + ",\"type\":\"" + std::string(xnote::storage::blobs::Sniff::typeName(blob.type)) + "\",\"created\":" + xnote::api::Json::escape(xnote::api::Wire::iso(blob.created)) + "}";
}

xnote::server::Response ok(const int status, const std::string& json)
{
    xnote::server::Response response;

    response.status = status;
    response.body = xnote::api::Json::data(json, 0);
    return response;
}

}

xnote::server::Response xnote::api::Blobs::upload(const xnote::server::Request& request) const
{
    xnote::storage::blobs::BlobService& service = this->_resolve(request, true);
    const std::string text = header(request, "content-length");
    const std::string type = header(request, "content-type");
    std::uint64_t length = 0;

    if (text.empty() || std::from_chars(text.data(), text.data() + text.size(), length).ec != std::errc()) bad("Content-Length is required");
    if (type.empty()) bad("Content-Type is required");
    if (!request.stream) bad("the body is not streamed");
    const xnote::storage::blobs::UploadResult result = service.upload(type, length, request.stream);
    const std::string json = blob_json(result.blob);

    return ok(result.reused ? 200 : 201, json.substr(0, json.size() - 1) + (result.reused ? ",\"reused\":true}" : ",\"reused\":false}"));
}

xnote::server::Response xnote::api::Blobs::download(const xnote::server::Request& request) const
{
    xnote::storage::blobs::BlobService& service = this->_resolve(request, false);
    const xnote::storage::blobs::Blob blob = service.info(request.params.at("id"));
    const bool sensitive = this->_sensitive(request);
    const std::string etag = "\"" + blob.id + "\"";
    const auto download = request.query.find("download");
    xnote::server::Response response;

    response.contentType = blob.mime;
    response.headers["Accept-Ranges"] = "bytes";
    response.headers["Content-Disposition"] = std::string(download != request.query.end() && download->second == "1" ? "attachment" : "inline") + "; filename=\"blob-" + blob.id + "." + std::string(xnote::storage::blobs::Sniff::extension(blob.mime)) + "\"";
    response.headers["Content-Security-Policy"] = "default-src 'none'; sandbox"; // opened on its own in a tab: nothing runs
    response.headers["Cross-Origin-Resource-Policy"] = "same-origin";
    if (sensitive) response.headers["Cache-Control"] = "no-store"; // no ETag, no validator of any kind
    else {
        response.headers["Cache-Control"] = "private, no-cache";
        response.headers["ETag"] = etag;
        const std::string match = header(request, "if-none-match");

        if (match == etag || match == "*") {
            response.status = 304;
            return response;
        }
    }
    response.source = std::make_shared<xnote::server::Source>();
    response.source->length = blob.size;
    response.source->read = [&service, blob](const std::uint64_t offset, const std::uint64_t count, const std::function<void(const std::span<const std::uint8_t> bytes)>& sink) {
        if (count == 0) return;
        service.read(blob, {offset, offset + count - 1}, sink);
    };
    return response;
}

xnote::server::Response xnote::api::Blobs::info(const xnote::server::Request& request) const // xstyle: ignore CPP-SINGLE-STATEMENT (uses a file-local helper)
{
    return ok(200, blob_json(this->_resolve(request, false).info(request.params.at("id"))));
}

xnote::server::Response xnote::api::Blobs::remove(const xnote::server::Request& request) const
{
    this->_resolve(request, true).remove(request.params.at("id"));
    return ok(200, "null");
}

xnote::server::Response xnote::api::Blobs::usage(const xnote::server::Request& request) const
{
    const xnote::storage::blobs::Usage usage = this->_resolve(request, false).usage();

    return ok(200, "{\"count\":" + std::to_string(usage.count) + ",\"bytes\":" + std::to_string(usage.bytes) + ",\"duress\":" + (usage.duress ? "true" : "false") + "}");
}
