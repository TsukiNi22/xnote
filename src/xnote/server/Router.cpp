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
##  @file Router.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/server/wire/Errors.hpp"
#include "xnote/server/Router.hpp"
#include <string_view>
#include <utility>
#include <cstddef>
#include <string>
#include <vector>

/* ------------------------------- helpers ------------------------------- */

namespace {

// "/a/b" -> {"a", "b"}; an empty segment (// or a trailing /) gives nothing: the path matches no route
bool split_path(const std::string_view path, std::vector<std::string>& parts)
{
    std::size_t from = 1;

    if (path.empty() || path.front() != '/') return false;
    if (path.size() == 1) return true; // "/"
    while (from <= path.size()) {
        std::size_t to = path.find('/', from);

        if (to == std::string_view::npos) to = path.size();
        if (to == from) return false;
        parts.emplace_back(path.substr(from, to - from));
        from = to + 1;
    }
    return true;
}

bool is_param(const std::string& part)
{
    return part.size() > 2 && part.front() == '{' && part.back() == '}';
}

int hex_value(const char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

const char* method_name(const xnote::server::Method method)
{
    switch (method) {
        case xnote::server::Method::Get: return "GET";
        case xnote::server::Method::Post: return "POST";
        case xnote::server::Method::Put: return "PUT";
        case xnote::server::Method::Patch: return "PATCH";
        case xnote::server::Method::Delete: return "DELETE";
    }
    return "GET";
}

} // namespace

/* ------------------------------- Router ------------------------------- */

void xnote::server::Router::add(const xnote::server::Method method, const std::string& pattern, xnote::server::Handler handler)
{
    xnote::server::Route route;

    if (!split_path(pattern, route.parts) || !handler) throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerInvalidPattern, pattern);
    for (const std::string& part: route.parts) {
        if (part.find('{') != std::string::npos && !is_param(part)) throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerInvalidPattern, pattern);
        if (!is_param(part)) ++route.literals;
    }
    route.method = method;
    route.handler = std::move(handler);
    this->_routes.push_back(std::move(route));
}

std::string xnote::server::Router::decode(const std::string_view segment)
{
    std::string out;

    out.reserve(segment.size());
    for (std::size_t i = 0; i < segment.size(); ++i) {
        if (segment[i] != '%') {
            out += segment[i];
            continue;
        }
        if (i + 2 >= segment.size()) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "bad % escape in the path");
        const int high = hex_value(segment[i + 1]);
        const int low = hex_value(segment[i + 2]);

        if (high < 0 || low < 0 || (high == 0 && low == 0)) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "bad % escape in the path");
        out += static_cast<char>(high * 16 + low);
        i += 2;
    }
    return out;
}

xnote::server::Response xnote::server::Router::dispatch(xnote::server::Request& request) const
{
    std::vector<std::string> parts;
    const xnote::server::Route* best = nullptr;
    std::string allowed;

    if (!split_path(request.path, parts)) return xnote::server::Errors::response(404, "server.not_found", "No such route");
    for (const xnote::server::Route& route: this->_routes) {
        bool match = route.parts.size() == parts.size();

        for (std::size_t i = 0; match && i < parts.size(); ++i)
            match = is_param(route.parts[i]) || route.parts[i] == parts[i];
        if (!match) continue;
        if (route.method != request.method) {
            if (!allowed.empty()) allowed += ", ";
            allowed += method_name(route.method);
            continue;
        }
        if (best == nullptr || route.literals > best->literals) best = &route;
    }
    if (best == nullptr) {
        if (allowed.empty()) return xnote::server::Errors::response(404, "server.not_found", "No such route");
        xnote::server::Response response = xnote::server::Errors::response(405, "server.method_not_allowed", "Method not allowed on this route");

        response.headers["Allow"] = allowed;
        return response;
    }
    request.params.clear();
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (!is_param(best->parts[i])) continue;
        request.params[best->parts[i].substr(1, best->parts[i].size() - 2)] = xnote::server::Router::decode(parts[i]);
    }
    return this->_around ? this->_around(request, best->handler) : best->handler(request);
}
