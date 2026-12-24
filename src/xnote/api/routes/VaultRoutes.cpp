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
##  @file VaultRoutes.cpp

File Description:
##  Vault routes and the masking of the generic record routes
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/vault/generator/Generator.hpp"
#include "xnote/api/routes/HistoryTools.hpp"
#include "xnote/api/routes/VaultRoutes.hpp"
#include "xnote/vault/generator/Ssh.hpp"
#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/vault/audit/Audit.hpp"
#include "xnote/vault/entry/Entry.hpp"
#include "xnote/vault/entry/Doc.hpp"
#include "xnote/vault/totp/Totp.hpp"
#include "xnote/api/wire/Errors.hpp"
#include "xnote/api/wire/Json.hpp"
#include <functional>
#include <yyjson.h>
#include <chrono>

#define XNOTE_AUDIT_PAGE 500 // entries read at once

namespace {

using xnote::api::HistoryTools;
using xnote::vault::Doc;
namespace generator = xnote::vault::generator;

std::string_view view(const xnote::crypto::SecureBuffer& buffer)
{
    return std::string_view(reinterpret_cast<const char*>(buffer.data()), buffer.size());
}

xnote::server::Response secret_response(const std::string& data)
{
    xnote::server::Response response = HistoryTools::ok(200, "{\"data\":" + data + "}");

    response.headers["Cache-Control"] = "no-store";
    return response;
}

// The base of the request, which must be a Vault base
xnote::api::Target vault_of(const xnote::api::Api& api, const xnote::server::Request& request)
{
    const xnote::api::Target target = HistoryTools::target(api, request, false);

    if (HistoryTools::mode(target) != "vault") throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultUnsupported);
    return target;
}

xnote::storage::Record entry_of(const xnote::api::Api& api, const xnote::server::Request& request)
{
    const xnote::api::Target target = vault_of(api, request);
    const std::string id = request.params.at("id");

    HistoryTools::checkId(id);
    const std::optional<xnote::storage::Record> record = target.store->get("entries", id);

    if (!record || record->deleted) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound);
    return *record;
}

std::string base64(const std::span<const std::uint8_t> bytes)
{
    return generator::encode(bytes, "base64");
}

/* options of the generator */
std::string text_of(yyjson_mut_val* root, const char* key, const std::string_view fallback = {})
{
    return std::string(Doc::text(root, key).value_or(fallback));
}

bool flag_of(yyjson_mut_val* root, const char* key, const bool fallback)
{
    yyjson_mut_val* value = Doc::member(root, key);

    return yyjson_mut_is_bool(value) ? yyjson_mut_is_true(value) : fallback;
}

std::size_t number_of(yyjson_mut_val* root, const char* key, const std::size_t fallback)
{
    yyjson_mut_val* value = Doc::member(root, key);

    return yyjson_mut_is_uint(value) ? static_cast<std::size_t>(yyjson_mut_get_uint(value)) : fallback;
}

generator::PasswordOptions password_options(yyjson_mut_val* root)
{
    constexpr std::array<const char*, 5> names = {"lower", "upper", "digits", "symbols", "custom"};
    generator::PasswordOptions options;
    yyjson_mut_val* min = Doc::member(root, "min");

    options.length = number_of(root, "length", options.length);
    options.lower = flag_of(root, "lower", true);
    options.upper = flag_of(root, "upper", true);
    options.digits = flag_of(root, "digits", true);
    options.symbols = flag_of(root, "symbols", true);
    if (flag_of(root, "custom", false)) options.custom = text_of(root, "customSet");
    options.exclude = text_of(root, "exclude");
    options.avoidAmbiguous = flag_of(root, "avoidAmbiguous", false);
    options.noRepeat = flag_of(root, "noRepeat", false);
    for (std::size_t i = 0; yyjson_mut_is_obj(min) && i < names.size(); ++i)
        options.min[i] = number_of(min, names[i], 1);
    return options;
}

std::string value_json(const xnote::crypto::SecureBuffer& value)
{
    return "{\"value\":" + xnote::api::Json::escape(view(value)) + "}";
}

std::string ssh_json(yyjson_mut_val* root)
{
    const std::optional<std::string_view> passphrase = Doc::text(root, "passphrase");
    const std::string_view text = passphrase.value_or(std::string_view());
    const xnote::vault::ssh::Key key = xnote::vault::ssh::generate(text_of(root, "algorithm", "ed25519"),
        xnote::crypto::SecureBuffer::from(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size())), text_of(root, "comment"));

    return "{\"type\":" + xnote::api::Json::escape(key.type) + ",\"public\":" + xnote::api::Json::escape(key.publicLine) + ",\"fingerprint\":" + xnote::api::Json::escape(key.fingerprint)
        + ",\"private\":" + xnote::api::Json::escape(view(key.privateText)) + "}";
}

} // namespace

xnote::storage::Record xnote::api::VaultRoutes::shown(const std::string_view mode, xnote::storage::Record record)
{
    if (xnote::vault::entry::applies(mode, record.kind)) record.data = xnote::vault::entry::redact(record.data);
    return record;
}

void xnote::api::VaultRoutes::install(xnote::server::Router& router)
{
    const std::function<void(const xnote::server::Method, const std::string&, xnote::server::Response (xnote::api::VaultRoutes::*)(const xnote::server::Request&) const)> add = [this, &router](const xnote::server::Method method, const std::string& path, xnote::server::Response (xnote::api::VaultRoutes::*route)(const xnote::server::Request&) const) {
        router.add(method, path, [this, route](const xnote::server::Request& request) {
            try {
                return (this->*route)(request);
            } catch (...) {
                return xnote::api::Errors::fromCurrent();
            }
        });
    };

    add(xnote::server::Method::Post, "/api/v1/b/{b}/entries/{id}/reveal", &xnote::api::VaultRoutes::reveal_);
    add(xnote::server::Method::Post, "/api/v1/b/{b}/entries/{id}/totp", &xnote::api::VaultRoutes::totp_);
    add(xnote::server::Method::Get, "/api/v1/b/{b}/vault/audit", &xnote::api::VaultRoutes::audit_);
    add(xnote::server::Method::Post, "/api/v1/vault/generate", &xnote::api::VaultRoutes::generate_);
    add(xnote::server::Method::Post, "/api/v1/vault/hash", &xnote::api::VaultRoutes::hash_);
}

xnote::server::Response xnote::api::VaultRoutes::reveal_(const xnote::server::Request& request) const
{
    const xnote::storage::Record record = entry_of(this->_api, request);
    const xnote::api::Json body = xnote::api::Json::parse(request.body);
    const std::optional<std::string> field = body.getString("field");

    if (!field) HistoryTools::badRequest("field is required");
    const xnote::crypto::SecureBuffer value = xnote::vault::entry::reveal(record.data, *field);

    return secret_response("{\"field\":" + xnote::api::Json::escape(*field) + ",\"value\":\"" + base64(value.span()) + "\"}");
}

xnote::server::Response xnote::api::VaultRoutes::totp_(const xnote::server::Request& request) const
{
    const xnote::storage::Record record = entry_of(this->_api, request);
    const std::optional<Doc> doc = Doc::parse(record.data);
    yyjson_mut_val* totp = doc ? Doc::member(doc->root(), "totp") : nullptr;
    const std::optional<std::string_view> seed = yyjson_mut_is_obj(totp) ? Doc::text(totp, "secret") : std::nullopt;
    const std::optional<xnote::crypto::SecureBuffer> key = seed ? xnote::vault::totp::seed(*seed) : std::nullopt;

    if (!key) throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultFieldNotFound);
    const std::size_t digits = number_of(totp, "digits", 6);
    const std::size_t period = number_of(totp, "period", 30);
    const xnote::vault::totp::Algorithm algorithm = xnote::vault::totp::algorithm(text_of(totp, "algo", "SHA1")).value_or(xnote::vault::totp::Algorithm::Sha1);

    if (digits < 6 || digits > 8 || period < 15 || period > 120) throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultInvalidEntry, "totp digits or period");
    const std::int64_t now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    const std::string code = xnote::vault::totp::code(*key, now, static_cast<unsigned>(digits), static_cast<unsigned>(period), algorithm);

    return secret_response("{\"code\":\"" + code + "\",\"remaining\":" + std::to_string(static_cast<std::int64_t>(period) - now % static_cast<std::int64_t>(period)) + ",\"period\":" + std::to_string(period) + "}");
}

xnote::server::Response xnote::api::VaultRoutes::audit_(const xnote::server::Request& request) const
{
    const xnote::api::Target target = vault_of(this->_api, request);
    std::vector<xnote::storage::Record> records;
    std::vector<xnote::vault::AuditItem> items;
    xnote::storage::Query query;
    const std::int64_t today = std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now()).time_since_epoch().count();

    query.kind = "entries";
    query.limit = XNOTE_AUDIT_PAGE;
    do {
        xnote::storage::Page page = target.store->list(query);

        for (xnote::storage::Record& record: page.records)
            records.push_back(std::move(record));
        query.cursor = page.next;
    } while (!query.cursor.empty());
    items.reserve(records.size());
    for (const xnote::storage::Record& record: records)
        items.push_back({record.id, record.data, record.updated});
    return secret_response(xnote::vault::audit(items, today));
}

// The body holds a passphrase for an SSH key: the server streams it into a SecureBuffer (Request::secret)
xnote::server::Response xnote::api::VaultRoutes::generate_(const xnote::server::Request& request) const
{
    const std::optional<Doc> doc = Doc::parse(request.secret ? view(*request.secret) : std::string_view(request.body));

    if (!doc) HistoryTools::badRequest("the body must be a JSON object");
    yyjson_mut_val* root = doc->root();
    const std::string type = text_of(root, "type");
    const std::string_view extra = Doc::text(root, "extra").value_or(std::string_view());

    generator::mix(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(extra.data()), extra.size()));
    if (type == "password") return secret_response(value_json(generator::password(password_options(root))));
    if (type == "passphrase") {
        generator::PassphraseOptions options;

        options.words = number_of(root, "words", options.words);
        options.separator = text_of(root, "separator", "-");
        options.capitalize = flag_of(root, "capitalize", false);
        options.number = flag_of(root, "number", false);
        return secret_response(value_json(generator::passphrase(options)));
    }
    if (type == "token") return secret_response(value_json(generator::token(number_of(root, "bytes", 32), text_of(root, "format", "hex"))));
    if (type == "ssh") return secret_response(ssh_json(root));
    throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultInvalidGenerator, "type must be password, passphrase, token or ssh");
}

// The body is the input itself (text or file, 64 MiB at most); ?steps=sha3-512,blake2b&format=hex
xnote::server::Response xnote::api::VaultRoutes::hash_(const xnote::server::Request& request) const
{
    const auto steps = request.query.find("steps");
    const auto format = request.query.find("format");
    std::vector<std::string> list;

    if (steps == request.query.end()) HistoryTools::badRequest("steps is required");
    for (std::size_t from = 0; from <= steps->second.size() && list.size() <= 4;) {
        const std::size_t to = std::min(steps->second.find(',', from), steps->second.size());

        list.push_back(steps->second.substr(from, to - from));
        from = to + 1;
    }
    const std::string value = generator::hash(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(request.body.data()), request.body.size()), list,
        format == request.query.end() ? std::string("hex") : format->second);

    return secret_response("{\"value\":" + xnote::api::Json::escape(value) + "}");
}
