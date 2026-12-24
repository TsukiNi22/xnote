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
##  @file CurlClient.cpp

File Description:
##  HTTP client on libcurl
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>               // utils::exception
#include "xnote/net/http/CurlClient.hpp"
#include "xnote/net/Url.hpp"             // xnote::net::parseUrl, isLocalHost
#include <x/net/socket/IpAddress.hpp>    // x::net::IpAddress
#include <curl/curl.h>                   // curl_easy_*
#include <algorithm>                     // std::min
#include <memory>                        // std::unique_ptr
#include <thread>                        // std::this_thread

#ifdef _WIN32
    #include <ws2tcpip.h>                // sockaddr_in6
#else
    #include <netinet/in.h>              // sockaddr_in6
    #include <sys/socket.h>              // socket
#endif

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
namespace net = xnote::net;
namespace http = xnote::net::http;

namespace {
constexpr int REDIRECTS_MAX = 5;

struct Sink {
    std::string* body = nullptr;
    std::size_t limit = 0;
    bool truncated = false;
};

std::size_t receive(const char* data, const std::size_t size, const std::size_t count, void* user)
{
    Sink& sink = *static_cast<Sink*>(user);
    const std::size_t taken = std::min(size * count, sink.limit - sink.body->size());

    sink.body->append(data, taken);
    if (taken == size * count) return taken;
    sink.truncated = true;
    return CURL_WRITEFUNC_ERROR;
}

// Direct route: the address the name resolved to is checked at the connection, so a DNS answer cannot point inside
curl_socket_t open_socket(void* user, const curlsocktype purpose, curl_sockaddr* address)
{
    bool& blocked = *static_cast<bool*>(user);
    std::optional<x::net::IpAddress> ip;

    if (address->family == AF_INET) ip = x::net::IpAddress::fromBytes(reinterpret_cast<const std::uint8_t*>(&reinterpret_cast<const sockaddr_in*>(&address->addr)->sin_addr), true); // xstyle: ignore LU-SOCKET (the address libcurl hands to its callback)
    else if (address->family == AF_INET6) ip = x::net::IpAddress::fromBytes(reinterpret_cast<const std::uint8_t*>(&reinterpret_cast<const sockaddr_in6*>(&address->addr)->sin6_addr), false);
    // The text goes back through parse, which maps "::ffff:a.b.c.d" to IPv4
    if (purpose != CURLSOCKTYPE_IPCXN || !ip || net::isLocalHost(ip->text())) {
        blocked = true;
        return CURL_SOCKET_BAD;
    }
    return socket(address->family, address->socktype, address->protocol);
}
} // namespace

http::CurlClient::CurlClient()
{
    static std::once_flag once;

    std::call_once(once, [](void) -> void { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

void http::CurlClient::wait_(const std::string& host, const std::chrono::milliseconds spacing) const
{
    if (spacing.count() == 0) return;
    // Held while waiting: the requests to a rate limited service go one after the other
    const std::lock_guard<std::mutex> lock(this->_mutex);

    if (this->_last.contains(host)) std::this_thread::sleep_until(this->_last.at(host) + spacing);
    this->_last[host] = std::chrono::steady_clock::now();
}

http::Reply http::CurlClient::send(const http::Call& call, const std::string& proxy) const
{
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    http::Reply reply;

    reply.url = call.url;
    std::string first; // host of the call: the only one allowLocal covers, a redirect never goes inside
    while (true) {
        const std::optional<net::Url> url = net::parseUrl(reply.url);

        if (!url) throw ErrorException(ExternalCode::NetInvalidUrl);
        if (first.empty()) first = url->host;
        const bool local = net::isLocalHost(url->host);
        const bool allowed = call.allowLocal && url->host == first;

        if (local && !allowed) throw ErrorException(ExternalCode::NetBlockedAddress);
        this->wait_(url->host, call.spacing);
        const std::unique_ptr<CURL, void (*)(CURL*)> easy(curl_easy_init(), curl_easy_cleanup);
        const std::string target = net::textOf(*url);
        curl_slist* list = nullptr;
        Sink sink{&reply.body, call.maxBytes, false};
        bool blocked = false;

        if (!easy) throw ErrorException(ExternalCode::NetRequestFailed, "libcurl");
        for (const std::string& header: call.headers)
            list = curl_slist_append(list, header.c_str());
        const std::unique_ptr<curl_slist, void (*)(curl_slist*)> headers(list, curl_slist_free_all);

        reply.body.clear();
        curl_easy_setopt(easy.get(), CURLOPT_URL, target.c_str());
        curl_easy_setopt(easy.get(), CURLOPT_PROTOCOLS_STR, "http,https");
        curl_easy_setopt(easy.get(), CURLOPT_USERAGENT, "xnote");
        curl_easy_setopt(easy.get(), CURLOPT_HTTPHEADER, headers.get());
        curl_easy_setopt(easy.get(), CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(easy.get(), CURLOPT_FOLLOWLOCATION, 0L);
        curl_easy_setopt(easy.get(), CURLOPT_TIMEOUT, static_cast<long>(call.timeout.count()));
        curl_easy_setopt(easy.get(), CURLOPT_ACCEPT_ENCODING, "");
        // Always set: "" turns the proxy of the environment off, and no host ever bypasses a proxy
        curl_easy_setopt(easy.get(), CURLOPT_PROXY, local ? "" : proxy.c_str());
        curl_easy_setopt(easy.get(), CURLOPT_NOPROXY, "");
        curl_easy_setopt(easy.get(), CURLOPT_WRITEFUNCTION, receive);
        curl_easy_setopt(easy.get(), CURLOPT_WRITEDATA, &sink);
        if (call.head) curl_easy_setopt(easy.get(), CURLOPT_NOBODY, 1L);
        if (proxy.empty() && !allowed) {
            curl_easy_setopt(easy.get(), CURLOPT_OPENSOCKETFUNCTION, open_socket);
            curl_easy_setopt(easy.get(), CURLOPT_OPENSOCKETDATA, &blocked);
        }
        const CURLcode code = curl_easy_perform(easy.get());
        const char* next = nullptr;
        const char* type = nullptr;

        if (blocked) throw ErrorException(ExternalCode::NetBlockedAddress);
        if (code != CURLE_OK && !sink.truncated) throw ErrorException(ExternalCode::NetRequestFailed, curl_easy_strerror(code));
        curl_easy_getinfo(easy.get(), CURLINFO_RESPONSE_CODE, &reply.status);
        curl_easy_getinfo(easy.get(), CURLINFO_CONTENT_TYPE, &type);
        curl_easy_getinfo(easy.get(), CURLINFO_REDIRECT_URL, &next);
        reply.contentType = type == nullptr ? "" : type;
        reply.truncated = sink.truncated;
        if (reply.status < 300 || reply.status >= 400 || next == nullptr || reply.redirects >= REDIRECTS_MAX) break;
        reply.url = next;
        ++reply.redirects;
    }
    reply.elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
    return reply;
}
