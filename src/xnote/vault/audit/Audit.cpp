/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Audit.cpp

File Description:
##  Health of the entries: weak, reused, old, expired
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/vault/audit/Strength.hpp"
#include "xnote/vault/audit/Audit.hpp"
#include "xnote/vault/entry/Doc.hpp"
#include <openssl/evp.h>
#include <algorithm>
#include <yyjson.h>
#include <charconv>
#include <chrono>
#include <array>
#include <map>
#include <set>

namespace {

using xnote::vault::Doc;
using Signature = std::array<unsigned char, 32>;

// Days since 1970-01-01 of a YYYY-MM-DD date
std::optional<std::int64_t> day_of(const std::string_view text)
{
    int year = 0;
    unsigned month = 0;
    unsigned day = 0;

    if (text.size() < 10 || std::from_chars(text.data(), text.data() + 4, year).ec != std::errc() || std::from_chars(text.data() + 5, text.data() + 7, month).ec != std::errc()
        || std::from_chars(text.data() + 8, text.data() + 10, day).ec != std::errc())
        return std::nullopt;
    const std::chrono::year_month_day date{std::chrono::year(year), std::chrono::month(month), std::chrono::day(day)};

    if (!date.ok()) return std::nullopt;
    return std::chrono::sys_days(date).time_since_epoch().count();
}

// Equal passwords have equal signatures; they never leave this file
Signature signature(const std::string_view password)
{
    Signature out{};

    if (EVP_Digest(password.data(), password.size(), out.data(), nullptr, EVP_sha256(), nullptr) != 1)
        throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultCryptoFailure, "SHA-256");
    return out;
}

struct Report {
    std::vector<std::string> weak;
    std::vector<std::string> old;
    std::vector<std::string> expired;
    std::vector<std::string> soon;
    std::vector<std::string> rotation;
    std::map<Signature, std::vector<std::string>> passwords; // signature -> ids
    std::set<std::string> atRisk;
    std::size_t checked = 0;
};

std::string item_json(const std::string& id, const std::string& more)
{
    return "{\"id\":\"" + id + "\"" + more + "}";
}

std::string_view password_of(yyjson_mut_val* root)
{
    yyjson_mut_val* fields = Doc::member(root, "fields");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_mut_val* field = nullptr;

    if (!yyjson_mut_is_arr(fields)) return {};
    yyjson_mut_arr_foreach(fields, index, count, field)
        if (yyjson_mut_is_obj(field) && Doc::text(field, "key") == "password") return Doc::text(field, "value").value_or(std::string_view());
    return {};
}

// Record ids are ULIDs (checked by the storage): they need no escape
void inspect(Report& report, const xnote::vault::AuditItem& item, const std::int64_t today)
{
    const std::optional<Doc> doc = Doc::parse(item.data);

    if (!doc) return;
    yyjson_mut_val* root = doc->root();
    const std::int64_t changed = day_of(Doc::text(root, "secretUpdated").value_or(Doc::text(root, "updated").value_or(std::string_view()))).value_or(item.updated / 86400000);
    const std::string_view password = password_of(root);
    const std::optional<std::int64_t> expires = day_of(Doc::text(root, "expires").value_or(std::string_view()));
    yyjson_mut_val* every = Doc::member(root, "rotateEvery");

    if (!password.empty()) {
        const xnote::vault::Strength strength = xnote::vault::strength(password);

        ++report.checked;
        report.passwords[signature(password)].push_back(item.id);
        if (strength.score <= 1) {
            report.weak.push_back(item_json(item.id, ",\"bits\":" + std::to_string(strength.bits) + ",\"score\":" + std::to_string(strength.score)));
            report.atRisk.insert(item.id);
        }
        if (today - changed > XNOTE_VAULT_OLD_DAYS) {
            report.old.push_back(item_json(item.id, ",\"days\":" + std::to_string(today - changed)));
            report.atRisk.insert(item.id);
        }
    }
    if (expires && *expires < today) report.expired.push_back(item_json(item.id, ",\"days\":" + std::to_string(*expires - today)));
    else if (expires && *expires - today <= XNOTE_VAULT_SOON_DAYS) report.soon.push_back(item_json(item.id, ",\"days\":" + std::to_string(*expires - today)));
    if (yyjson_mut_is_int(every) && yyjson_mut_get_sint(every) > 0 && changed + yyjson_mut_get_sint(every) < today)
        report.rotation.push_back(item_json(item.id, ",\"days\":" + std::to_string(changed + yyjson_mut_get_sint(every) - today)));
}

std::string array_of(const std::vector<std::string>& items)
{
    std::string out = "[";

    for (const std::string& item: items)
        out += (out.size() > 1 ? "," : "") + item;
    return out + "]";
}

} // namespace

std::string xnote::vault::audit(const std::vector<xnote::vault::AuditItem>& items, const std::int64_t today)
{
    Report report;
    std::vector<std::string> reused;
    std::vector<std::string> groups;

    for (const xnote::vault::AuditItem& item: items)
        inspect(report, item, today);
    for (const auto& [sig, ids]: report.passwords) {
        if (ids.size() < 2) continue;
        const std::string name = "r" + std::to_string(groups.size() + 1); // the group number stands for the signature
        std::string members;

        for (const std::string& id: ids) {
            members += (members.empty() ? "\"" : ",\"") + id + "\"";
            reused.push_back(item_json(id, ",\"sig\":\"" + name + "\""));
            report.atRisk.insert(id);
        }
        groups.push_back("{\"sig\":\"" + name + "\",\"ids\":[" + members + "]}");
    }
    const std::int64_t penalty = static_cast<std::int64_t>(report.weak.size() * 8 + reused.size() * 6 + report.old.size() * 3 + report.expired.size() * 10
        + report.soon.size() * 3 + report.rotation.size() * 5);

    return "{\"weak\":" + array_of(report.weak) + ",\"reused\":" + array_of(reused) + ",\"old\":" + array_of(report.old) + ",\"expired\":" + array_of(report.expired)
        + ",\"soon\":" + array_of(report.soon) + ",\"rotation\":" + array_of(report.rotation) + ",\"groups\":" + array_of(groups)
        + ",\"score\":" + std::to_string(std::clamp<std::int64_t>(100 - penalty, 0, 100)) + ",\"checked\":" + std::to_string(report.checked)
        + ",\"atRisk\":" + std::to_string(report.atRisk.size()) + "}";
}
