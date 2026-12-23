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
##  @file BasesBody.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/api/routes/BasesBody.hpp"
#include "xnote/crypto/SecureBuffer.hpp"
#include "xnote/api/wire/Wire.hpp"
#include <string_view>
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

#define XNOTE_SECRET_MAX 1024 // bytes of a passphrase
#define XNOTE_DEPTH_MAX 8 // nesting of the bodies of these routes

using utils::exception::ErrorException;
using utils::exception::ExternalCode;

/* ------------------------------- helpers ------------------------------- */

namespace {

[[noreturn]] void bad_passphrase(const std::string& info)
{
    throw ErrorException(ExternalCode::InstallInvalidPassphrase, info);
}

int sextet(const char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

// The text of a JSON string (between the quotes) without escapes: only \/ is allowed in a base64 value
xnote::crypto::SecureBuffer unescape_secret(const std::string_view body)
{
    xnote::crypto::SecureBuffer text;

    text.reserve(body.size());
    for (std::size_t i = 0; i < body.size(); i++) {
        std::uint8_t c = static_cast<std::uint8_t>(body[i]);

        if (c == '\\') {
            if (i + 1 >= body.size() || body[i + 1] != '/') bad_passphrase("not base64");
            c = '/';
            i++;
        }
        text.append({&c, 1});
    }
    return text;
}

} // namespace

/* ------------------------------- decode ------------------------------- */

xnote::crypto::SecureBuffer xnote::api::BasesBody::decode(const std::string_view base64)
{
    std::string_view text = base64;
    std::size_t padding = 0;

    while (!text.empty() && text.back() == '=') {
        text.remove_suffix(1);
        padding++;
    }
    if (text.empty() || padding > 2 || text.size() > (XNOTE_SECRET_MAX * 4 / 3) + 4 || text.size() % 4 == 1 || (padding > 0 && (text.size() + padding) % 4 != 0)) bad_passphrase("not base64");
    const std::size_t size = text.size() * 3 / 4;

    if (size == 0 || size > XNOTE_SECRET_MAX) bad_passphrase("size");
    xnote::crypto::SecureBuffer out(size);
    std::uint32_t bits = 0;
    int count = 0;
    std::size_t at = 0;

    for (const char c: text) {
        const int value = sextet(c);

        if (value < 0) bad_passphrase("not base64");
        bits = (bits << 6) | static_cast<std::uint32_t>(value);
        count += 6;
        if (count >= 8) {
            count -= 8;
            out[at++] = static_cast<std::uint8_t>((bits >> count) & 0xff);
        }
    }
    return out;
}

/* ------------------------------- split ------------------------------- */

namespace {

struct Level {
    char kind; // { or [
    std::string key; // last key of an object (raw text)
    bool expectKey = false;
};

// The end of the JSON string that starts at raw[from] (a quote): the index of the closing quote
std::size_t string_end(const std::string_view raw, const std::size_t from)
{
    for (std::size_t i = from + 1; i < raw.size(); i++) {
        if (raw[i] == '\\') i++;
        else if (raw[i] == '"') return i;
    }
    xnote::api::Wire::badRequest("not JSON");
}

} // namespace

xnote::api::BasesBodyParts xnote::api::BasesBody::split(const std::string_view raw)
{
    xnote::api::BasesBodyParts parts;
    std::vector<Level> stack;
    std::string current; // the key just read, when the next string is its value

    parts.redacted.reserve(raw.size());
    for (std::size_t i = 0; i < raw.size(); i++) {
        const char c = raw[i];

        if (c == '"') {
            const std::size_t end = string_end(raw, i);
            const std::string_view inner = raw.substr(i + 1, end - i - 1);

            if (!stack.empty() && stack.back().kind == '{' && stack.back().expectKey) { // a key
                stack.back().key = std::string(inner);
                stack.back().expectKey = false;
            } else if (!stack.empty() && stack.back().kind == '{') { // a value of the object
                const bool top = stack.size() == 1 && stack.back().key == "passphrase";
                const bool deep = stack.size() == 2 && stack.back().key == "passphrase" && stack.front().key == "duress";

                if ((top && parts.hasPassphrase) || (deep && parts.hasDuress)) xnote::api::Wire::badRequest("duplicate passphrase");
                if (top || deep) {
                    xnote::crypto::SecureBuffer text = unescape_secret(inner);
                    xnote::crypto::SecureBuffer secret = xnote::api::BasesBody::decode(std::string_view(reinterpret_cast<const char*>(text.data()), text.size()));

                    if (top) {
                        parts.passphrase = std::move(secret);
                        parts.hasPassphrase = true;
                    } else {
                        parts.duress = std::move(secret);
                        parts.hasDuress = true;
                    }
                    parts.redacted += "\"\"";
                    i = end;
                    continue;
                }
            }
            parts.redacted.append(raw.substr(i, end - i + 1));
            i = end;
            continue;
        }
        if (c == '{' || c == '[') {
            if (stack.size() >= XNOTE_DEPTH_MAX) xnote::api::Wire::badRequest("too deep");
            stack.push_back({c, "", c == '{'});
        } else if (c == '}' || c == ']') {
            if (stack.empty()) xnote::api::Wire::badRequest("not JSON");
            stack.pop_back();
        } else if (c == ',' && !stack.empty() && stack.back().kind == '{') {
            stack.back().expectKey = true;
        }
        parts.redacted += c;
    }
    return parts;
}

/* ------------------------------- request bodies ------------------------------- */

#define XNOTE_BODY_MAX 16384 // bytes of the body of create, unlock and install

std::string_view xnote::api::BasesBody::secretText(const xnote::server::Request& request)
{
    if (request.secret == nullptr) return {};
    if (request.secret->size() > XNOTE_BODY_MAX) throw ErrorException(ExternalCode::ServerPayloadTooLarge);
    return std::string_view(reinterpret_cast<const char*>(request.secret->data()), request.secret->size());
}

xnote::api::Json xnote::api::BasesBody::parse(const xnote::api::BasesBodyParts& parts)
{
    xnote::api::Json json = xnote::api::Json::parse(parts.redacted, XNOTE_BODY_MAX);

    if (!json.isObject()) xnote::api::Wire::badRequest("body");
    // a passphrase the scanner did not take (a repeated key, an escaped key) would stay in the clear: refused
    if (json.has("passphrase") && (!parts.hasPassphrase || json.getString("passphrase").value_or("x") != "")) xnote::api::Wire::badRequest("passphrase");
    return json;
}

std::optional<std::string> xnote::api::BasesBody::optString(const xnote::api::Json& json, const std::string_view key)
{
    if (!json.has(key) || json.getRaw(key).value_or("null") == "null") return std::nullopt;
    const std::optional<std::string> value = json.getString(key);

    if (!value) xnote::api::Wire::badRequest(std::string(key));
    return value;
}

std::optional<bool> xnote::api::BasesBody::optBool(const xnote::api::Json& json, const std::string_view key)
{
    if (!json.has(key)) return std::nullopt;
    const std::string raw = json.getRaw(key).value_or("null");

    if (raw == "null") return std::nullopt;
    if (raw != "true" && raw != "false") xnote::api::Wire::badRequest(std::string(key));
    return raw == "true";
}

xnote::install::CreateRequest xnote::api::BasesBody::createRequest(const xnote::api::Json& json, const xnote::api::BasesBodyParts& parts, const bool withoutSecrets)
{
    xnote::install::CreateRequest create;

    create.mode = json.getString("mode").value_or("");
    create.preset = json.getString("preset").value_or("");
    create.encrypted = xnote::api::BasesBody::optBool(json, "encrypted");
    create.sensitive = xnote::api::BasesBody::optBool(json, "sensitive");
    create.name = json.getString("name").value_or("");
    create.owner = xnote::api::BasesBody::optString(json, "owner").value_or("");
    create.alias = xnote::api::BasesBody::optString(json, "alias");
    create.theme = xnote::api::BasesBody::optString(json, "theme");
    create.displayName = xnote::api::BasesBody::optString(json, "displayName");
    create.displayNameAck = xnote::api::BasesBody::optBool(json, "displayNameAck").value_or(false);
    if (json.has("maxFailures")) {
        const std::optional<std::int64_t> failures = json.getInt("maxFailures");

        if (!failures || *failures < 0 || *failures > 1000) xnote::api::Wire::badRequest("maxFailures");
        create.maxFailures = static_cast<int>(*failures);
    }
    create.hasPassphrase = parts.hasPassphrase;
    if (json.has("duress") && json.getRaw("duress").value_or("null") != "null") {
        if (!json.isObject("duress")) xnote::api::Wire::badRequest("duress");
        const xnote::api::Json inner = xnote::api::Json::parse(json.getRaw("duress").value_or("{}"), XNOTE_BODY_MAX);

        if (!withoutSecrets && (!parts.hasDuress || inner.getString("passphrase").value_or("x") != "")) throw ErrorException(ExternalCode::InstallInvalidPassphrase, "duress passphrase");
        create.hasDuress = true;
        create.duressAction = inner.getString("action").value_or("");
    }
    return create;
}
