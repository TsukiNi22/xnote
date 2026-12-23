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
##  @file Handoff.cpp

File Description:
##  Second launch of the same install: the record of the running copy, the proof, the contact
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/crypto/SecureBuffer.hpp"
#include "xnote/crypto/Random.hpp"
#include "xnote/core/app/Handoff.hpp"
#include "xnote/crypto/Kdf.hpp"
#include <system_error>
#include <string_view>
#include <filesystem>
#include <httplib.h>
#include <algorithm>
#include <optional>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <vector>
#include <thread>
#include <chrono>
#include <span>

/* ------------------------------- helpers ------------------------------- */

namespace {

constexpr std::size_t TOKEN_HEX = 64;
constexpr std::size_t RECORD_MAX = 256; // the file is three short lines: more is not ours

std::string hex(const std::span<const std::uint8_t> bytes)
{
    static constexpr char DIGITS[] = "0123456789abcdef";
    std::string out;

    for (const std::uint8_t byte: bytes) {
        out += DIGITS[byte >> 4];
        out += DIGITS[byte & 15];
    }
    return out;
}

bool is_hex(const std::string_view text)
{
    return std::all_of(text.begin(), text.end(), [](const char c) {return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');});
}

} // namespace

/* ------------------------------- Handoff ------------------------------- */

xnote::core::Handoff::Handoff(const std::filesystem::path& folder, const std::string& key): _folder(folder), _key(key)
{
    /* Nothing */
}

xnote::core::Handoff::~Handoff()
{
    this->release();
}

std::filesystem::path xnote::core::Handoff::record_(void) const
{
    return this->_folder / (this->_key + ".run");
}

std::filesystem::path xnote::core::Handoff::runtimeFolder(void)
{
    #ifdef _WIN32
        const char* local = std::getenv("LOCALAPPDATA");

        return local != nullptr && local[0] != '\0' ? std::filesystem::path(local) / "xnote" / "run" : std::filesystem::path();
    #else
        const char* runtime = std::getenv("XDG_RUNTIME_DIR");

        if (runtime != nullptr && runtime[0] == '/') return std::filesystem::path(runtime) / "xnote";
        return std::filesystem::path("/tmp") / ("xnote-" + xnote::core::user_tag());
    #endif
}

std::string xnote::core::Handoff::keyOf(const std::filesystem::path& place)
{
    std::error_code error;
    const std::filesystem::path real = std::filesystem::weakly_canonical(place, error);
    const std::string text = (error ? place : real).generic_string();
    xnote::crypto::SecureBuffer ikm;

    ikm.append(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));

    const std::string_view info = "xnote handoff key";
    const xnote::crypto::SecureBuffer key = xnote::crypto::kdf::hkdf(ikm, {}, std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(info.data()), info.size()), 8, xnote::crypto::Digest::Sha256);

    return hex(std::span<const std::uint8_t>(key.data(), key.size()));
}

std::string xnote::core::Handoff::proof(const std::string_view token)
{
    xnote::crypto::SecureBuffer ikm;
    const std::string_view info = "xnote handoff proof";

    ikm.append(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(token.data()), token.size()));

    const xnote::crypto::SecureBuffer out = xnote::crypto::kdf::hkdf(ikm, {}, std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(info.data()), info.size()), 32, xnote::crypto::Digest::Sha256);

    return hex(std::span<const std::uint8_t>(out.data(), out.size()));
}

std::optional<xnote::core::HandoffRecord> xnote::core::Handoff::parse(const std::string_view text)
{
    xnote::core::HandoffRecord record;
    bool port = false;
    bool pid = false;
    std::size_t at = 0;

    if (text.size() > RECORD_MAX) return std::nullopt;
    while (at < text.size()) {
        const std::size_t end = std::min(text.find('\n', at), text.size());
        const std::string_view line = text.substr(at, end - at);
        const std::size_t equals = line.find('=');

        at = end + 1;
        if (equals == std::string_view::npos) continue;

        const std::string_view name = line.substr(0, equals);
        const std::string_view value = line.substr(equals + 1);
        unsigned long number = 0;
        const std::from_chars_result result = std::from_chars(value.data(), value.data() + value.size(), number);

        if (name == "token") {
            if (value.size() != TOKEN_HEX || !is_hex(value)) return std::nullopt;
            record.token = std::string(value);
        } else if (name == "port" || name == "pid") {
            if (result.ec != std::errc() || result.ptr != value.data() + value.size()) return std::nullopt;
            if (name == "port") {
                if (number == 0 || number > 65535) return std::nullopt;
                record.port = static_cast<std::uint16_t>(number);
                port = true;
            } else {
                record.pid = static_cast<long>(number);
                pid = true;
            }
        }
    }
    if (!port || !pid || record.token.empty()) return std::nullopt;
    return record;
}

xnote::core::Claim xnote::core::Handoff::claim(void)
{
    if (this->_lock != -1) return xnote::core::Claim::Owner;
    if (this->_folder.empty() || !xnote::core::private_folder(this->_folder)) return xnote::core::Claim::Unavailable;

    const int taken = xnote::core::lock_file(this->_folder / (this->_key + ".lock"), this->_lock);

    if (taken == 0) return xnote::core::Claim::Owner;
    return taken == 1 ? xnote::core::Claim::Taken : xnote::core::Claim::Unavailable;
}

bool xnote::core::Handoff::publish(const std::uint16_t port)
{
    const std::vector<std::uint8_t> random = xnote::crypto::random::bytes(TOKEN_HEX / 2);
    const std::filesystem::path record = this->record_();
    const std::filesystem::path temporary = this->_folder / (this->_key + ".tmp");
    std::error_code error;

    if (this->_lock == -1) return false;
    this->_token = hex(random);
    std::filesystem::remove(temporary, error);
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);

        if (!out) return false;
        xnote::core::restrict_file(temporary); // closed before the token is written
        out << "port=" << port << "\ntoken=" << this->_token << "\npid=" << xnote::core::current_pid() << "\n";
        out.flush();
        if (!out) return false;
    }
    std::filesystem::rename(temporary, record, error); // atomic replace: a reader sees the old record or the new one
    return !error;
}

xnote::core::HandoffAnswer xnote::core::Handoff::contact(const std::chrono::milliseconds wait) const
{
    xnote::core::HandoffAnswer answer;
    const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + wait;

    do {
        std::ifstream in(this->record_(), std::ios::binary);
        std::string text(RECORD_MAX + 1, '\0');

        if (in && xnote::core::private_file(this->record_())) { // a record that is not ours or is open to others is not believed
            in.read(text.data(), static_cast<std::streamsize>(text.size()));
            text.resize(static_cast<std::size_t>(in.gcount()));

            const std::optional<xnote::core::HandoffRecord> record = xnote::core::Handoff::parse(text);

            if (record.has_value()) {
                httplib::Client http("127.0.0.1", record->port);

                http.set_connection_timeout(1, 0);
                http.set_read_timeout(3, 0);
                http.set_write_timeout(3, 0);

                const httplib::Result result = http.Post("/handoff", httplib::Headers{{"X-Xnote-Handoff", record->token}}, std::string(), "application/json");

                if (result && result->status == 204) {
                    const std::string given = result->get_header_value("X-Xnote-Proof");
                    const std::string expected = xnote::core::Handoff::proof(record->token);

                    // Only the process that read the token can give this: the port may belong to anything else
                    if (given.size() == expected.size() && xnote::crypto::memory::equal(given.data(), expected.data(), given.size())) {
                        answer.reached = true;
                        answer.focused = result->get_header_value("X-Xnote-Focused") == "1";
                        answer.pid = record->pid;
                        return answer;
                    }
                }
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    } while (std::chrono::steady_clock::now() < end);
    return answer;
}

bool xnote::core::Handoff::accepts(const std::string_view presented) const noexcept
{
    return !this->_token.empty() && presented.size() == this->_token.size() && xnote::crypto::memory::equal(presented.data(), this->_token.data(), presented.size());
}

void xnote::core::Handoff::release(void) noexcept
{
    std::error_code error;

    if (this->_lock == -1) return;
    std::filesystem::remove(this->record_(), error);
    xnote::core::unlock_file(this->_lock);
    this->_lock = -1;
    this->_token.clear();
}
