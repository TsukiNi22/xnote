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
#include "xnote/crypto/SecureBuffer.hpp"
#include "xnote/api/BasesBody.hpp"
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

[[noreturn]] void bad_request(const std::string& info)
{
    throw ErrorException(ExternalCode::ApiBadRequest, info);
}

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
    bad_request("not JSON");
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

                if ((top && parts.hasPassphrase) || (deep && parts.hasDuress)) bad_request("duplicate passphrase");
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
            if (stack.size() >= XNOTE_DEPTH_MAX) bad_request("too deep");
            stack.push_back({c, "", c == '{'});
        } else if (c == '}' || c == ']') {
            if (stack.empty()) bad_request("not JSON");
            stack.pop_back();
        } else if (c == ',' && !stack.empty() && stack.back().kind == '{') {
            stack.back().expectKey = true;
        }
        parts.redacted += c;
    }
    return parts;
}
