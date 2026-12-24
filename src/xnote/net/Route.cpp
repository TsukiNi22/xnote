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
##  @file Route.cpp

File Description:
##  Route of the requests and its confirmations
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>         // utils::exception
#include "xnote/core/json/Doc.hpp" // xnote::json::Doc
#include "xnote/net/Route.hpp"
#include "xnote/net/Url.hpp"       // xnote::net::parseUrl
#include <functional>              // std::function
#include <algorithm>               // std::any_of, std::find
#include <yyjson.h>                // yyjson_mut_*

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::json::Doc;
namespace net = xnote::net;

namespace {
// "socks5h://host:port" (names resolved by the proxy), empty for anything else
std::string socks_of(std::string text)
{
    for (const std::string_view scheme: {"socks5h://", "socks5://"}) {
        if (!text.starts_with(scheme)) continue;
        const std::optional<net::Url> url = net::parseUrl("http://" + text.substr(scheme.size()));

        if (!url || url->port == 0 || url->path != "/") return "";
        return "socks5h://" + text.substr(scheme.size());
    }
    return "";
}
} // namespace

std::string_view net::nameOf(const net::Route route)
{
    if (route == net::Route::Direct) return "direct";
    return route == net::Route::Socks ? "socks" : "tor";
}

net::Settings net::readSettings(const std::string_view json)
{
    net::Settings settings;
    const std::optional<Doc> doc = Doc::parse(json);

    if (!doc) return settings;
    const std::string_view route = Doc::text(doc->root(), "route").value_or("");
    const std::string searxng(Doc::text(doc->root(), "searxng").value_or(""));
    yyjson_mut_val* disabled = Doc::member(doc->root(), "disabled");
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;

    if (route == "direct") settings.route = net::Route::Direct;
    else if (route == "socks") settings.route = net::Route::Socks;
    settings.socks = socks_of(std::string(Doc::text(doc->root(), "socks").value_or("")));
    if (net::parseUrl(searxng)) settings.searxng = searxng;
    settings.hibpKey = std::string(Doc::text(doc->root(), "hibpKey").value_or(""));
    settings.scripts = Doc::flag(doc->root(), "scripts");
    settings.lookups = Doc::flag(doc->root(), "lookups");
    yyjson_mut_arr_foreach(disabled, index, count, item)
        if (yyjson_mut_is_str(item) && settings.disabled.size() < 256) settings.disabled.emplace_back(yyjson_mut_get_str(item));
    return settings;
}

std::string net::writeSettings(const net::Settings& settings, const bool keys)
{
    std::optional<Doc> doc = Doc::parse("{}");
    yyjson_mut_doc* raw = doc->get();
    yyjson_mut_val* root = doc->root();
    const std::string_view route = net::nameOf(settings.route);

    yyjson_mut_obj_add_strncpy(raw, root, "route", route.data(), route.size());
    yyjson_mut_obj_add_strcpy(raw, root, "socks", settings.socks.c_str());
    yyjson_mut_obj_add_strcpy(raw, root, "searxng", settings.searxng.c_str());
    if (keys) yyjson_mut_obj_add_strcpy(raw, root, "hibpKey", settings.hibpKey.c_str());
    else yyjson_mut_obj_add_bool(raw, root, "hasHibpKey", !settings.hibpKey.empty());
    yyjson_mut_obj_add_bool(raw, root, "scripts", settings.scripts);
    yyjson_mut_obj_add_bool(raw, root, "lookups", settings.lookups);
    yyjson_mut_val* disabled = yyjson_mut_obj_add_arr(raw, root, "disabled");

    for (const std::string& id: settings.disabled)
        yyjson_mut_arr_add_strcpy(raw, disabled, id.c_str());
    return doc->write();
}

bool net::lowers(const net::Settings& before, const net::Settings& after)
{
    // the more private a route, the higher
    const std::function<int(const net::Route)> rank = [](const net::Route route) {
        if (route == net::Route::Direct) return 0;
        return route == net::Route::Socks ? 1 : 2;
    };

    if (rank(after.route) < rank(before.route) || after.socks != before.socks) return true;
    if ((after.scripts && !before.scripts) || (after.lookups && !before.lookups)) return true;
    return std::any_of(before.disabled.begin(), before.disabled.end(), [&after](const std::string& source) {
        return std::find(after.disabled.begin(), after.disabled.end(), source) == after.disabled.end();
    });
}

void net::checkChange(const net::Settings& before, const net::Settings& after, const int level, const net::Confirm& confirm)
{
    const bool direct = after.route == net::Route::Direct && before.route != net::Route::Direct;

    if (direct && (!confirm.first || (level > 0 && !confirm.again))) throw ErrorException(ExternalCode::NetConfirmationRequired, "direct route: the site sees your address");
    if (after.scripts && !before.scripts && !confirm.first) throw ErrorException(ExternalCode::NetConfirmationRequired, "scripts of the viewed pages");
    if ((level & 2) != 0 && after.lookups && !before.lookups && !confirm.first) throw ErrorException(ExternalCode::NetConfirmationRequired, "lookups of a sensitive base");
}

void net::checkRun(const net::Settings& settings, const int level, const net::Confirm& confirm)
{
    if ((level & 2) != 0 && !settings.lookups) throw ErrorException(ExternalCode::NetDisabled);
    if (settings.route == net::Route::Direct && level > 0 && !confirm.first) throw ErrorException(ExternalCode::NetConfirmationRequired, "direct run of a protected base");
}
