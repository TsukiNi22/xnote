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
##  @file Bases.cpp

File Description:
##  Routes of the bases: GET and POST /bases, unlock and lock of a sealed base, the panic wipe (ARCHITECTURE section 6, M2 contract)
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/BaseCatalog.hpp"
#include "xnote/install/InstallType.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/api/IRecordStore.hpp"
#include "xnote/api/BasesBody.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/api/Errors.hpp"
#include "xnote/api/Json.hpp"
#include "xnote/api/Wire.hpp"
#include "xnote/api/Api.hpp"
#include <shared_mutex>
#include <string_view>
#include <exception>
#include <optional>
#include <cstdint>
#include <utility>
#include <string>
#include <vector>
#include <map>

#define XNOTE_BODY_MAX 16384 // bytes of the body of create and unlock

using utils::exception::ErrorException;
using utils::exception::ExternalCode;

/* ------------------------------- helpers ------------------------------- */

namespace {

[[noreturn]] void bad_request(const std::string& info)
{
    throw ErrorException(ExternalCode::ApiBadRequest, info);
}

xnote::api::BaseInfo to_info(const xnote::install::BaseEntry& entry)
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

// A member that may be absent or null
std::optional<std::string> opt_string(const xnote::api::Json& json, const std::string_view key)
{
    if (!json.has(key) || json.getRaw(key).value_or("null") == "null") return std::nullopt;
    const std::optional<std::string> value = json.getString(key);

    if (!value) bad_request(std::string(key));
    return value;
}

std::optional<bool> opt_bool(const xnote::api::Json& json, const std::string_view key)
{
    if (!json.has(key)) return std::nullopt;
    const std::string raw = json.getRaw(key).value_or("null");

    if (raw == "null") return std::nullopt;
    if (raw != "true" && raw != "false") bad_request(std::string(key));
    return raw == "true";
}

// The body of create and unlock: the server streams it into request.secret (a SecureBuffer, request.body stays empty)
std::string_view secret_text(const xnote::server::Request& request)
{
    if (request.secret == nullptr) return {};
    if (request.secret->size() > XNOTE_BODY_MAX) throw ErrorException(ExternalCode::ServerPayloadTooLarge);
    return std::string_view(reinterpret_cast<const char*>(request.secret->data()), request.secret->size());
}

xnote::api::Json parse_body(const xnote::api::BasesBodyParts& parts)
{
    xnote::api::Json json = xnote::api::Json::parse(parts.redacted, XNOTE_BODY_MAX);

    if (!json.isObject()) bad_request("body");
    // a passphrase the scanner did not take (a repeated key, an escaped key) would stay in the clear: refused
    if (json.has("passphrase") && (!parts.hasPassphrase || json.getString("passphrase").value_or("x") != "")) bad_request("passphrase");
    return json;
}

xnote::server::Response base_response(const xnote::api::BaseInfo& info, const int status)
{
    xnote::server::Response response;

    response.status = status;
    response.body = xnote::api::Json::data(xnote::api::Wire::base(info), 0);
    return response;
}

} // namespace

/* ------------------------------- setup ------------------------------- */

void xnote::api::Api::publish_(const std::string_view type, const std::string_view json) const
{
    xnote::api::Publisher publisher;

    {
        std::shared_lock<std::shared_mutex> lock(this->_lock);

        publisher = this->_publisher;
    }
    if (publisher) publisher(type, json);
}

void xnote::api::Api::lockBase(const std::string& id) const
{
    if (this->_catalog == nullptr) throw ErrorException(ExternalCode::ApiBaseNotFound);
    const bool wasOpen = this->_catalog->isUnlocked(id);
    std::exception_ptr failure;

    {
        std::unique_lock<std::shared_mutex> lock(this->_lock);
        const auto it = this->_bases.find(id);

        if (it != this->_bases.end() && it->second.info.kind == "sealed") { // no request reaches the store from now on
            it->second.store = nullptr;
            it->second.info.locked = true;
            it->second.info.open = false;
            it->second.info.readOnly = false;
        }
    }
    try {
        (void)this->_catalog->lock(id);
    } catch (const ErrorException& e) {
        if (e.getCode() == static_cast<utils::exception::InternalCode>(ExternalCode::InstallNotSealed) || e.getCode() == static_cast<utils::exception::InternalCode>(ExternalCode::ApiBaseNotFound) || e.getCode() == static_cast<utils::exception::InternalCode>(ExternalCode::InstallBaseDestroyed)) throw;
        failure = std::current_exception(); // the last save failed: the base is locked anyway
    }
    if (wasOpen) this->notify_(id, false);
    if (wasOpen) this->publish_("lock", "{\"base\":" + xnote::api::Json::escape(id) + "}");
    if (failure) std::rethrow_exception(failure);
}

void xnote::api::Api::wipeAll(void) const
{
    if (this->_catalog != nullptr) this->_catalog->wipeAll();
    std::unique_lock<std::shared_mutex> lock(this->_lock);

    for (auto &[id, entry]: this->_bases) {
        if (entry.info.level == 0) continue;
        entry.store = nullptr;
        entry.info.locked = true;
        entry.info.open = false;
        entry.info.readOnly = false;
    }
}

/* ------------------------------- routes ------------------------------- */

xnote::server::Response xnote::api::Api::getBases_(_unused const xnote::server::Request& request) const
{
    std::vector<xnote::api::BaseInfo> infos;
    std::map<std::string, xnote::api::Api::Entry> registry;
    xnote::server::Response response;
    std::string items = "[";

    {
        std::shared_lock<std::shared_mutex> lock(this->_lock);

        registry = this->_bases;
    }
    if (this->_catalog != nullptr) {
        for (const xnote::install::BaseEntry& entry: this->_catalog->list()) {
            xnote::api::BaseInfo info = to_info(entry);
            const auto it = registry.find(entry.id);

            info.open = it != registry.end() && it->second.store != nullptr && !it->second.info.locked && !entry.locked;
            if (info.open) info.readOnly = it->second.info.readOnly;
            registry.erase(entry.id);
            infos.push_back(info);
        }
    }
    for (const auto &[id, entry]: registry) // the bases the app added itself
        infos.push_back(entry.info);
    for (const xnote::api::BaseInfo& info: infos) {
        if (items.size() > 1) items += ",";
        items += xnote::api::Wire::base(info);
    }
    items += "]";
    response.body = xnote::api::Json::data(items, 0);
    return response;
}

xnote::server::Response xnote::api::Api::createBase_(const xnote::server::Request& request) const
{
    if (this->_catalog == nullptr) throw ErrorException(ExternalCode::ServerNotFound);
    xnote::api::BasesBodyParts parts = xnote::api::BasesBody::split(secret_text(request));
    const xnote::api::Json json = parse_body(parts);
    xnote::install::CreateRequest create;

    create.mode = json.getString("mode").value_or("");
    create.preset = json.getString("preset").value_or("");
    create.encrypted = opt_bool(json, "encrypted");
    create.sensitive = opt_bool(json, "sensitive");
    create.name = json.getString("name").value_or("");
    create.owner = opt_string(json, "owner").value_or("");
    create.alias = opt_string(json, "alias");
    create.theme = opt_string(json, "theme");
    create.displayName = opt_string(json, "displayName");
    create.displayNameAck = opt_bool(json, "displayNameAck").value_or(false);
    if (json.has("maxFailures")) {
        const std::optional<std::int64_t> failures = json.getInt("maxFailures");

        if (!failures || *failures < 0 || *failures > 1000) bad_request("maxFailures");
        create.maxFailures = static_cast<int>(*failures);
    }
    create.hasPassphrase = parts.hasPassphrase;
    if (json.has("duress") && json.getRaw("duress").value_or("null") != "null") {
        if (!json.isObject("duress")) bad_request("duress");
        const xnote::api::Json inner = xnote::api::Json::parse(json.getRaw("duress").value_or("{}"), XNOTE_BODY_MAX);

        if (!parts.hasDuress || inner.getString("passphrase").value_or("x") != "") throw ErrorException(ExternalCode::InstallInvalidPassphrase, "duress passphrase");
        create.hasDuress = true;
        create.duressAction = inner.getString("action").value_or("");
    }
    xnote::install::OpenedBase opened = this->_catalog->create(create, parts.hasPassphrase ? &parts.passphrase : nullptr, parts.hasDuress ? &parts.duress : nullptr);
    xnote::api::BaseInfo info = to_info(opened.entry);

    info.open = true;
    if (opened.store != nullptr) this->register_(info, *opened.store);
    this->notify_(info.id, true);
    return base_response(info, 201);
}

xnote::server::Response xnote::api::Api::unlockBase_(const xnote::server::Request& request) const
{
    if (this->_catalog == nullptr) throw ErrorException(ExternalCode::ServerNotFound);
    const std::string id = request.params.at("b");
    const xnote::install::BaseEntry entry = this->_catalog->find(id);

    this->_catalog->checkUnlock(entry); // before the body: a refused base never reads its passphrase
    if (this->_catalog->isUnlocked(id)) throw ErrorException(ExternalCode::InstallAlreadyUnlocked);
    xnote::api::BasesBodyParts parts = xnote::api::BasesBody::split(secret_text(request));
    const xnote::api::Json json = parse_body(parts);
    const bool readOnly = opt_bool(json, "readOnly").value_or(false);

    if (!parts.hasPassphrase) throw ErrorException(ExternalCode::InstallInvalidPassphrase, "passphrase");
    xnote::install::UnlockOutcome outcome = this->_catalog->unlock(id, parts.passphrase, readOnly);

    if (outcome.status == xnote::install::UnlockStatus::Destroyed) {
        {
            std::unique_lock<std::shared_mutex> lock(this->_lock);

            this->_bases.erase(id);
        }
        throw ErrorException(ExternalCode::InstallBaseDestroyed);
    }
    if (outcome.status == xnote::install::UnlockStatus::WrongPassphrase) {
        const std::string remaining = outcome.remaining ? std::to_string(*outcome.remaining) : "null";

        return xnote::api::Errors::response(403, "install.wrong_passphrase", "Wrong passphrase", "{\"remaining\":" + remaining + "}");
    }
    xnote::api::BaseInfo info = to_info(outcome.opened.entry);

    info.open = true;
    if (outcome.opened.store != nullptr) this->register_(info, *outcome.opened.store);
    this->notify_(info.id, true);
    return base_response(info, 200);
}

xnote::server::Response xnote::api::Api::openBase_(const xnote::server::Request& request) const
{
    if (this->_catalog == nullptr) throw ErrorException(ExternalCode::ServerNotFound);
    const std::string id = request.params.at("b");
    bool readOnly = false;
    xnote::install::OpenedBase opened;

    if (!request.body.empty()) { // optional: {"readOnly": bool}; an Open base has no passphrase, the body is no secret
        const xnote::api::Json json = xnote::api::Json::parse(request.body, XNOTE_BODY_MAX);

        if (!json.isObject() || json.has("passphrase")) bad_request("body");
        readOnly = opt_bool(json, "readOnly").value_or(false);
    }
    opened = this->_catalog->open(id, readOnly);
    xnote::api::BaseInfo info = to_info(opened.entry);

    info.open = true;
    if (opened.store != nullptr) this->register_(info, *opened.store);
    this->notify_(info.id, true);
    return base_response(info, 200);
}

xnote::server::Response xnote::api::Api::lockBase_(const xnote::server::Request& request) const
{
    if (this->_catalog == nullptr) throw ErrorException(ExternalCode::ServerNotFound);
    const std::string id = request.params.at("b");

    this->_catalog->find(id); // ApiBaseNotFound, InstallBaseDestroyed
    this->lockBase(id);
    xnote::api::BaseInfo info = to_info(this->_catalog->find(id));
    xnote::server::Response response = base_response(info, 200);

    response.headers["Clear-Site-Data"] = "\"cache\", \"storage\"";
    return response;
}
