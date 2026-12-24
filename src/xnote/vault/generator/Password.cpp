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
##  @file Password.cpp

File Description:
##  Passwords, passphrases and tokens from the CSPRNG
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/vault/generator/Generator.hpp"
#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/crypto/Random.hpp"
#include "xnote/crypto/Kdf.hpp"
#include "Words.hpp"
#include <openssl/rand.h>
#include <functional>
#include <algorithm>
#include <cctype>

#define XNOTE_EXTRA_MAX (64 << 10) // bytes of extra entropy taken into account

namespace {

constexpr std::array<std::string_view, 4> SETS = {"abcdefghijklmnopqrstuvwxyz", "ABCDEFGHIJKLMNOPQRSTUVWXYZ", "0123456789", "!@#$%^&*-_=+?.,:;~"};
constexpr std::string_view AMBIGUOUS = "O0oIl1|";

[[noreturn]] void invalid(const std::string& why)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultInvalidGenerator, why);
}

struct Class {
    std::string chars;
    std::size_t min = 0;
};

// The enabled classes, excluded characters removed, a character belongs to one class only
std::vector<Class> classes_of(const xnote::vault::generator::PasswordOptions& options)
{
    const std::array<std::string_view, 5> sources = {options.lower ? SETS[0] : "", options.upper ? SETS[1] : "", options.digits ? SETS[2] : "", options.symbols ? SETS[3] : "", options.custom};
    std::string seen = options.exclude + std::string(options.avoidAmbiguous ? AMBIGUOUS : "");
    std::vector<Class> out;

    for (std::size_t i = 0; i < sources.size(); ++i) {
        Class found;

        for (const char c: sources[i]) {
            if (c <= ' ' || c >= 0x7F || seen.find(c) != std::string::npos) continue;
            seen.push_back(c);
            found.chars.push_back(c);
        }
        found.min = std::min<std::size_t>(options.min[i], 32);
        if (options.noRepeat) found.min = std::min(found.min, found.chars.size());
        if (!found.chars.empty()) out.push_back(std::move(found));
    }
    return out;
}

} // namespace

void xnote::vault::generator::mix(const std::span<const std::uint8_t> extra)
{
    if (extra.empty()) return;
    xnote::crypto::SecureBuffer input = xnote::crypto::random::secret(64);
    constexpr std::string_view info = "xnote extra entropy";

    input.append(extra.first(std::min<std::size_t>(extra.size(), XNOTE_EXTRA_MAX)));
    const xnote::crypto::SecureBuffer derived = xnote::crypto::kdf::hkdf(input, {}, std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(info.data()), info.size()), 64);

    RAND_add(derived.data(), static_cast<int>(derived.size()), 0.0); // additional input: no entropy is claimed
}

xnote::crypto::SecureBuffer xnote::vault::generator::password(const xnote::vault::generator::PasswordOptions& options)
{
    if (options.length < 4 || options.length > 128) invalid("length must be 4 to 128");
    const std::vector<Class> classes = classes_of(options);
    std::string pool;
    std::size_t required = 0;

    for (const Class& entry: classes) {
        pool += entry.chars;
        required += entry.min;
    }
    if (pool.empty()) invalid("no character left to draw from");
    std::size_t length = std::max(options.length, std::min<std::size_t>(required, 128));

    if (options.noRepeat) length = std::min(length, pool.size());
    xnote::crypto::SecureBuffer out;
    std::string used;
    const std::function<void(const std::string&)> pick = [&](const std::string& chars) {
        std::string left = chars;

        if (options.noRepeat) std::erase_if(left, [&used](const char c) {return used.find(c) != std::string::npos;});
        if (left.empty()) return;
        const std::uint8_t c = static_cast<std::uint8_t>(left[xnote::crypto::random::uniform(left.size())]);

        used.push_back(static_cast<char>(c));
        out.append(std::span<const std::uint8_t>(&c, 1));
    };

    out.reserve(length);
    for (const Class& entry: classes)
        for (std::size_t i = 0; i < entry.min && out.size() < length; ++i)
            (void)pick(entry.chars);
    while (out.size() < length)
        (void)pick(pool);
    for (std::size_t i = out.size() - 1; i > 0; --i) // Fisher-Yates: the required characters do not stay first
        std::swap(out[i], out[xnote::crypto::random::uniform(i + 1)]);
    xnote::crypto::memory::wipe(used.data(), used.size());
    return out;
}

xnote::crypto::SecureBuffer xnote::vault::generator::passphrase(const xnote::vault::generator::PassphraseOptions& options)
{
    if (options.words < 3 || options.words > 12) invalid("words must be 3 to 12");
    if (options.separator.size() > 4) invalid("separator is too long");
    const std::size_t numbered = options.number ? xnote::crypto::random::uniform(options.words) : options.words;
    xnote::crypto::SecureBuffer out;
    const std::function<void(std::string_view)> append = [&out](const std::string_view text) {
        out.append(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
    };

    out.reserve(options.words * 12);
    for (std::size_t i = 0; i < options.words; ++i) {
        if (i > 0) append(options.separator);
        const std::size_t at = out.size();

        append(WORDS[xnote::crypto::random::uniform(WORDS.size())]);
        if (options.capitalize) out[at] = static_cast<std::uint8_t>(std::toupper(out[at]));
        if (i != numbered) continue;
        append(std::string(1, static_cast<char>('0' + xnote::crypto::random::uniform(10))));
        append(std::string(1, static_cast<char>('0' + xnote::crypto::random::uniform(10))));
    }
    return out;
}

xnote::crypto::SecureBuffer xnote::vault::generator::token(const std::size_t bytes, const std::string_view format)
{
    if (bytes < 1 || bytes > 1024) invalid("bytes must be 1 to 1024");
    const xnote::crypto::SecureBuffer raw = xnote::crypto::random::secret(bytes);
    std::string text = xnote::vault::generator::encode(raw.span(), format);
    xnote::crypto::SecureBuffer out = xnote::crypto::SecureBuffer::from(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));

    xnote::crypto::memory::wipe(text.data(), text.size());
    return out;
}
