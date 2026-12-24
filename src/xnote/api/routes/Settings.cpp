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
##  @file Settings.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Targets.hpp"
#include "xnote/install/wizard/Wizard.hpp"
#include "xnote/install/wizard/Roles.hpp"
#include "xnote/api/routes/BasesBody.hpp"
#include "xnote/install/BaseCatalog.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/api/wire/Errors.hpp"
#include "xnote/api/wire/Json.hpp"
#include "xnote/api/wire/Wire.hpp"
#include "xnote/api/Api.hpp"
#include <system_error>
#include <shared_mutex>
#include <string_view>
#include <filesystem>
#include <optional>
#include <utility>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <vector>
#include <thread>
#include <mutex>

namespace fs = std::filesystem;
using utils::exception::ErrorException;
using utils::exception::ExternalCode;

namespace {

std::string u8(const fs::path& path)
{
    const std::u8string text = path.generic_u8string();

    return std::string(text.begin(), text.end());
}

std::string flag(const bool value)
{
    return value ? "true" : "false";
}

std::string opt_text(const std::string& text)
{
    return text.empty() ? "null" : xnote::api::Json::escape(text);
}

}

/* ------------------------------- scan ------------------------------- */

xnote::server::Response xnote::api::Api::scanBases_(const xnote::server::Request& request) const
{
    this->mainOnly_();
    if (this->_catalog == nullptr) throw ErrorException(ExternalCode::ServerNotFound);
    std::vector<fs::path> places;
    std::error_code error;

    if (!request.body.empty()) {
        const xnote::api::Json json = xnote::api::Json::parse(request.body, 8192);

        if (!json.isObject()) throw ErrorException(ExternalCode::ApiBadRequest, "body");
        const std::optional<std::string> path = xnote::api::BasesBody::optString(json, "path");

        if (path) {
            const fs::path folder = xnote::install::Targets::normalize(fs::path(std::u8string(path->begin(), path->end())));

            if (!fs::is_directory(folder, error)) throw ErrorException(ExternalCode::InstallInvalidTarget, "not a folder");
            places = {folder, folder / "bases"};
        }
    }
    if (places.empty()) { // the usual places
        places.push_back(this->_install.folder);
        for (const xnote::install::FolderTarget& one: this->_install.targets->folders())
            places.push_back(one.path / "bases");
        for (const xnote::install::RemovableDrive& drive: this->_install.targets->removable())
            places.push_back(drive.path / "xnote" / "bases");
    }
    std::string items = "[";
    xnote::server::Response response;

    for (const xnote::install::BaseEntry& entry: this->_catalog->scan(places)) {
        std::string one = xnote::api::Wire::base(xnote::api::Wire::infoOf(entry));

        one.pop_back();
        one += ",\"folder\":" + xnote::api::Json::escape(u8(entry.folder)) + "}";
        if (items.size() > 1) items += ",";
        items += one;
    }
    response.body = xnote::api::Json::data(items + "]", 0);
    return response;
}

/* ------------------------------- settings ------------------------------- */

namespace {

// null while the reason is none
std::string lock_reason(const bool main, const xnote::install::BaseEntry& entry, const bool unlocked)
{
    if (main) return "main_role";
    if (entry.kind != "sealed") return "not_sealed";
    if (!unlocked) return "base_locked";
    if (entry.readOnly) return "read_only";
    return {};
}

std::string settings_json(const bool main, const xnote::install::BaseEntry& entry, const bool unlocked)
{
    const std::string reason = lock_reason(main, entry, unlocked);
    const bool sealed = entry.kind == "sealed";

    return "{\"alias\":" + xnote::api::Json::escape(entry.alias) + ",\"displayName\":" + (sealed ? opt_text(entry.displayName) : std::string("null"))
        + ",\"maxFailures\":" + (sealed && entry.maxFailures >= 0 ? std::to_string(entry.maxFailures) : std::string("null")) + ",\"editable\":" + flag(reason.empty())
        + ",\"lockReason\":" + (reason.empty() ? std::string("null") : xnote::api::Json::escape(reason)) + "}";
}

// 0 = no self-destruct: removing it, or allowing more failures, protects less (a limit not known is the default one)
bool weaker_limit(const int now, const int next)
{
    const int current = now < 0 ? XNOTE_FAILURES_DEFAULT : now;

    return current != 0 && (next == 0 || next > current);
}

}

xnote::server::Response xnote::api::Api::getSettings_(const xnote::server::Request& request) const
{
    if (this->_catalog == nullptr) throw ErrorException(ExternalCode::ServerNotFound);
    const std::string id = request.params.at("b");
    const xnote::install::BaseEntry entry = this->_catalog->find(id); // ApiBaseNotFound, InstallBaseDestroyed
    xnote::server::Response response;

    response.body = xnote::api::Json::data(settings_json(this->_install.role == xnote::install::AppRole::Main, entry, this->_catalog->isUnlocked(id)), 0);
    return response;
}

xnote::server::Response xnote::api::Api::putSettings_(const xnote::server::Request& request) const
{
    if (this->_catalog == nullptr) throw ErrorException(ExternalCode::ServerNotFound);
    const std::string id = request.params.at("b");
    const xnote::api::Json json = xnote::api::Json::parse(request.body, 8192);
    xnote::install::ListingChange change;

    if (!json.isObject() || json.has("passphrase")) throw ErrorException(ExternalCode::ApiBadRequest, "body");
    change.alias = xnote::api::BasesBody::optString(json, "alias");
    if (json.has("displayName")) change.displayName = xnote::api::BasesBody::optString(json, "displayName").value_or(""); // null removes it
    change.displayNameAck = xnote::api::BasesBody::optBool(json, "displayNameAck").value_or(false);
    if (json.has("maxFailures")) {
        const std::optional<std::int64_t> failures = json.getInt("maxFailures");

        if (!failures || *failures < 0 || *failures > 1000) throw ErrorException(ExternalCode::ApiBadRequest, "maxFailures");
        change.maxFailures = static_cast<int>(*failures);
    }
    if (!change.alias && !change.displayName && !change.maxFailures) throw ErrorException(ExternalCode::ApiBadRequest, "nothing to change");
    if (this->_install.role == xnote::install::AppRole::Main) throw ErrorException(ExternalCode::InstallSettingsLocked);
    if (request.remote && change.maxFailures) {
        const xnote::install::BaseEntry before = this->_catalog->find(id);

        if (before.kind == "sealed" && weaker_limit(before.maxFailures, *change.maxFailures)) return xnote::api::Errors::protectionHostOnly();
    }
    const xnote::install::BaseEntry entry = this->_catalog->setListing(id, change);
    xnote::server::Response response;

    response.body = xnote::api::Json::data(settings_json(false, entry, true), 0);
    return response;
}
