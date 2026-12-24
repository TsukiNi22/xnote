/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Links.cpp

File Description:
##  The state of a link and its cleaned page
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>         // utils::exception
#include "xnote/net/Fingerprint.hpp" // xnote::net::sha256Hex
#include "xnote/core/json/Doc.hpp" // xnote::json::Doc
#include "xnote/links/Filter.hpp"  // xnote::links::cleanUrl
#include "xnote/links/Links.hpp"
#include "xnote/net/Url.hpp"       // xnote::net::encode
#include <yyjson.h>                // yyjson_mut_val

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
namespace links = xnote::links;
namespace http = xnote::net::http;

namespace {
constexpr long SLOW = 5000; // milliseconds

http::Call call_of(const std::string_view url, const std::size_t max)
{
    http::Call call;

    call.url = links::cleanUrl(url);
    if (call.url.empty()) throw ErrorException(ExternalCode::NetInvalidUrl);
    call.maxBytes = max;
    return call;
}
} // namespace

std::string_view links::nameOf(const links::Status status)
{
    static constexpr std::string_view NAMES[] = {"ok", "redirect", "slow", "gone", "dead", "archived"};

    return NAMES[static_cast<std::size_t>(status)];
}

links::Status links::statusOf(const long code, const int redirects, const long elapsed)
{
    if (code == 404 || code == 410) return links::Status::Gone;
    // 401, 403 and 429 answer: the page is there
    if (code == 0 || code >= 500 || (code >= 400 && code != 401 && code != 403 && code != 405 && code != 429)) return links::Status::Dead;
    if (redirects > 0) return links::Status::Redirect;
    return elapsed > SLOW ? links::Status::Slow : links::Status::Ok;
}

std::string links::archivedCopy(const std::string_view json)
{
    const std::optional<xnote::json::Doc> doc = xnote::json::Doc::parse(json);

    if (!doc) return "";
    yyjson_mut_val* snapshots = xnote::json::Doc::member(doc->root(), "archived_snapshots");
    yyjson_mut_val* closest = yyjson_mut_is_obj(snapshots) ? xnote::json::Doc::member(snapshots, "closest") : nullptr;

    if (!yyjson_mut_is_obj(closest) || !xnote::json::Doc::flag(closest, "available")) return "";
    std::string url(xnote::json::Doc::text(closest, "url").value_or(""));

    if (url.starts_with("http://web.archive.org/")) url.insert(4, "s");
    return url.starts_with("https://web.archive.org/") ? url : "";
}

links::Check links::check(const http::IClient& client, const std::string_view url, const std::string& proxy)
{
    links::Check result;
    http::Call call = call_of(url, 4096); // the status only: the body is cut at once

    result.url = call.url;
    try {
        const http::Reply reply = client.send(call, proxy);

        result.code = reply.status;
        result.url = reply.url;
        result.elapsed = static_cast<long>(reply.elapsed.count());
        result.status = links::statusOf(reply.status, reply.redirects, result.elapsed);
    } catch (const utils::exception::IException& error) {
        if (error.getCode() != static_cast<utils::exception::InternalCode>(ExternalCode::NetRequestFailed)) throw;
        result.status = links::Status::Dead;
    }
    if (result.status != links::Status::Dead && result.status != links::Status::Gone) return result;
    http::Call wayback;

    wayback.url = "https://archive.org/wayback/available?url=" + xnote::net::encode(call.url);
    try {
        result.archive = links::archivedCopy(client.send(wayback, proxy).body);
    } catch (const utils::exception::IException&) {
        result.archive.clear(); // the state of the link is still told
    }
    if (!result.archive.empty()) result.status = links::Status::Archived;
    return result;
}

links::Snapshot links::read(const http::IClient& client, const std::string_view url, const std::string& proxy)
{
    const http::Reply reply = client.send(call_of(url, 4 << 20), proxy);
    links::Snapshot snapshot;

    if (reply.status != 200) throw ErrorException(ExternalCode::NetRequestFailed, "status " + std::to_string(reply.status));
    if (!reply.contentType.starts_with("text/html") && !reply.contentType.starts_with("application/xhtml")) throw ErrorException(ExternalCode::NetRequestFailed, "not a page");
    snapshot.url = reply.url;
    snapshot.sha256 = xnote::net::sha256Hex(reply.body);
    snapshot.page = links::readPage(reply.body, reply.url);
    return snapshot;
}
