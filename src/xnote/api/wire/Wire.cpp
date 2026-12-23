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
##  @file Wire.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/StorageType.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/api/wire/Json.hpp"
#include "xnote/api/wire/Wire.hpp"
#include <string_view>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include <cmath>

std::string_view xnote::api::Wire::opName(const xnote::storage::Op op)
{
    switch (op) {
        case xnote::storage::Op::Create: return "create";
        case xnote::storage::Op::Update: return "update";
        case xnote::storage::Op::Delete: return "delete";
        case xnote::storage::Op::Revert: return "revert";
    }
    return "update";
}

std::string xnote::api::Wire::iso(const std::int64_t ms)
{
    // civil date from days since 1970 (Howard Hinnant's algorithm), no locale and no gmtime: same text on every platform
    const std::int64_t seconds = ms >= 0 ? ms / 1000 : -((-ms + 999) / 1000);
    const std::int64_t millis = ms - seconds * 1000;
    const std::int64_t days = (seconds >= 0 ? seconds : seconds - 86399) / 86400;
    const std::int64_t rest = seconds - days * 86400;
    const std::int64_t z = days + 719468;
    const std::int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const std::int64_t doe = z - era * 146097;
    const std::int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const std::int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const std::int64_t mp = (5 * doy + 2) / 153;
    const std::int64_t day = doy - (153 * mp + 2) / 5 + 1;
    const std::int64_t month = mp < 10 ? mp + 3 : mp - 9;
    const std::int64_t year = yoe + era * 400 + (month <= 2 ? 1 : 0);
    char text[40];

    std::snprintf(text, sizeof(text), "%04lld-%02lld-%02lldT%02lld:%02lld:%02lld.%03lldZ", static_cast<long long>(year), static_cast<long long>(month), static_cast<long long>(day),
        static_cast<long long>(rest / 3600), static_cast<long long>(rest % 3600 / 60), static_cast<long long>(rest % 60), static_cast<long long>(millis));
    return text;
}

std::string xnote::api::Wire::record(const xnote::storage::Record& record, const std::vector<std::string>& fields)
{
    std::string out = "{\"id\":" + xnote::api::Json::escape(record.id);

    out += ",\"rev\":" + std::to_string(record.rev);
    out += ",\"created\":\"" + xnote::api::Wire::iso(record.created) + "\"";
    out += ",\"updated\":\"" + xnote::api::Wire::iso(record.updated) + "\"";
    out += ",\"data\":" + (fields.empty() ? record.data : xnote::api::Json::pick(record.data, fields));
    out += "}";
    return out;
}

std::string xnote::api::Wire::list(const xnote::storage::Page& page, const std::vector<std::string>& fields)
{
    std::string out = "{\"data\":[";

    for (std::size_t i = 0; i < page.records.size(); ++i) {
        if (i > 0) out += ",";
        out += xnote::api::Wire::record(page.records[i], fields);
    }
    out += "],\"rev\":" + std::to_string(page.rev) + ",\"next\":";
    out += page.next.empty() ? "null" : xnote::api::Json::escape(page.next);
    out += "}";
    return out;
}

std::string xnote::api::Wire::change(const std::string_view base, const xnote::storage::Change& change)
{
    std::string out = "{\"base\":" + xnote::api::Json::escape(base);

    out += ",\"kind\":" + xnote::api::Json::escape(change.kind);
    out += ",\"id\":" + xnote::api::Json::escape(change.id);
    out += ",\"op\":" + xnote::api::Json::escape(xnote::api::Wire::opName(change.op));
    out += ",\"rev\":" + std::to_string(change.rev);
    out += ",\"author\":" + xnote::api::Json::escape(change.author.name);
    out += "}";
    return out;
}

std::string xnote::api::Wire::base(const xnote::api::BaseInfo& info)
{
    std::string out = "{\"id\":" + xnote::api::Json::escape(info.id);

    out += ",\"alias\":" + xnote::api::Json::escape(info.alias.empty() ? info.id : info.alias);
    out += ",\"displayName\":" + (info.displayName.empty() ? std::string("null") : xnote::api::Json::escape(info.displayName));
    out += ",\"name\":" + (info.locked ? std::string("null") : xnote::api::Json::escape(info.name)); // encrypted while locked
    out += ",\"mode\":" + xnote::api::Json::escape(info.mode);
    out += ",\"kind\":" + xnote::api::Json::escape(info.kind);
    out += ",\"level\":" + std::to_string(info.level);
    out += std::string(",\"encrypted\":") + ((info.level & 1) != 0 ? "true" : "false");
    out += std::string(",\"sensitive\":") + ((info.level & 2) != 0 ? "true" : "false");
    out += std::string(",\"readOnly\":") + (info.readOnly && !info.locked ? "true" : "false");
    out += ",\"owner\":" + (info.locked ? std::string("null") : xnote::api::Json::escape(info.owner));
    out += ",\"created\":" + (info.locked ? std::string("null") : xnote::api::Json::escape(info.created));
    out += std::string(",\"locked\":") + (info.locked ? "true" : "false");
    out += std::string(",\"open\":") + (info.open ? "true" : "false");
    out += std::string(",\"refused\":") + (info.refused ? "true" : "false");
    out += "}";
    return out;
}

xnote::api::BaseInfo xnote::api::Wire::infoOf(const xnote::install::BaseEntry& entry)
{
    xnote::api::BaseInfo info;

    info.id = entry.id;
    info.alias = entry.alias;
    info.displayName = entry.displayName;
    info.mode = entry.mode;
    info.kind = entry.kind;
    info.level = entry.level;
    info.name = entry.name;
    info.owner = entry.owner;
    info.created = entry.created;
    info.locked = entry.locked;
    info.open = !entry.locked;
    info.readOnly = entry.readOnly;
    info.refused = entry.refused;
    return info;
}

std::string xnote::api::Wire::session(const xnote::api::SessionInfo& info)
{
    std::string out = "{\"role\":" + xnote::api::Json::escape(info.role);

    out += ",\"appRole\":" + xnote::api::Json::escape(info.appRole);
    out += ",\"version\":" + xnote::api::Json::escape(info.version);
    out += ",\"lang\":" + xnote::api::Json::escape(info.lang);
    out += ",\"route\":" + xnote::api::Json::escape(info.route);
    out += ",\"window\":{\"kind\":" + xnote::api::Json::escape(info.windowKind) + ",\"name\":" + xnote::api::Json::escape(info.windowName) + "}";
    out += std::string(",\"readOnly\":") + (info.readOnly ? "true" : "false");
    out += ",\"launchBase\":" + (info.launchBase.empty() ? std::string("null") : xnote::api::Json::escape(info.launchBase));
    out += "}";
    return out;
}

void xnote::api::Wire::badRequest(const std::string& info)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, info);
}

std::uint64_t xnote::api::Wire::number(const std::string& text, const char* what)
{
    std::uint64_t value = 0;

    if (text.empty() || text.size() > 18) xnote::api::Wire::badRequest(std::string("invalid ") + what);
    for (const char c: text) {
        if (c < '0' || c > '9') xnote::api::Wire::badRequest(std::string("invalid ") + what);
        value = value * 10 + static_cast<std::uint64_t>(c - '0');
    }
    return value;
}

std::string xnote::api::Wire::score(const double score)
{
    char text[32] = {};
    const std::to_chars_result end = std::to_chars(text, text + sizeof(text) - 1, std::round(score * 1000) / 1000, std::chars_format::fixed, 3);
    std::string out(text, end.ptr);

    while (out.size() > 1 && out.back() == '0' && out.find('.') != std::string::npos)
        out.pop_back();
    if (!out.empty() && out.back() == '.') out.pop_back();
    return out;
}
