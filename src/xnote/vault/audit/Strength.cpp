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
##  @file Strength.cpp

File Description:
##  Strength estimate of a password
\**************************************************************/

#include "xnote/vault/audit/Strength.hpp"
#include "xnote/crypto/SecureMemory.hpp"
#include <algorithm>
#include <string>
#include <array>
#include <cmath>
#include <set>

namespace {

constexpr std::array<std::string_view, 28> COMMON = {"password", "passw0rd", "admin", "administrator", "root", "123456", "12345678", "123456789", "qwerty", "azerty", "letmein", "welcome", "abc123",
    "iloveyou", "dragon", "monkey", "master", "login", "secret", "changeme", "default", "guest", "0000", "1234", "111111", "football", "sunshine", "princess"};
constexpr std::array<std::string_view, 7> SEQUENCES = {"abcdefghijklmnopqrstuvwxyz", "0123456789", "qwertyuiop", "asdfghjkl", "zxcvbnm", "azertyuiop", "qsdfghjklm"};

// UTF-8 to code points (a broken byte counts for itself)
std::u32string decode(const std::string_view text)
{
    std::u32string out;

    out.reserve(text.size());
    for (const char raw: text) {
        const unsigned char c = static_cast<unsigned char>(raw);

        if ((c & 0xC0) == 0x80 && !out.empty() && out.back() >= 0x80) out.back() = (out.back() << 6) | (c & 0x3F);
        else out.push_back(c);
    }
    return out;
}

char32_t lower(const char32_t c)
{
    return c >= U'A' && c <= U'Z' ? c + 32 : c;
}

bool is_letter(const char32_t c)
{
    return lower(c) >= U'a' && lower(c) <= U'z';
}

bool is_digit(const char32_t c)
{
    return c >= U'0' && c <= U'9';
}

double pool_size(const std::u32string_view text)
{
    bool low = false;
    bool up = false;
    bool digit = false;
    bool symbol = false;
    bool wide = false;

    for (const char32_t c: text) {
        low = low || (c >= U'a' && c <= U'z');
        up = up || (c >= U'A' && c <= U'Z');
        digit = digit || is_digit(c);
        symbol = symbol || (c >= U' ' && c < 0x7F && !is_letter(c) && !is_digit(c));
        wide = wide || c > 0x7F;
    }
    const int pool = (low ? 26 : 0) + (up ? 26 : 0) + (digit ? 10 : 0) + (symbol ? 33 : 0) + (wide ? 32 : 0);

    return pool == 0 ? 1 : pool;
}

// A "word": letters only, 3 to 9 long, with vowels
bool is_word(const std::u32string_view token)
{
    std::size_t vowels = 0;
    std::size_t consonants = 0;

    if (token.size() < 3 || token.size() > 9 || !std::all_of(token.begin(), token.end(), is_letter)) return false;
    for (const char32_t c: token) {
        const bool vowel = std::u32string_view(U"aeiouy").find(lower(c)) != std::u32string_view::npos;

        vowels += vowel ? 1 : 0;
        consonants = vowel ? 0 : consonants + 1;
        if (consonants >= 4) return false;
    }
    return static_cast<double>(vowels) / static_cast<double>(token.size()) >= 0.2;
}

std::size_t sequence_loss(const std::u32string_view text)
{
    std::size_t lost = 0;

    for (std::size_t i = 0; i + 2 < text.size(); ++i) {
        std::string forward;

        for (std::size_t j = i; j < i + 3; ++j)
            forward.push_back(lower(text[j]) < 0x80 ? static_cast<char>(lower(text[j])) : '\x01');
        const std::string backward(forward.rbegin(), forward.rend());

        if (std::any_of(SEQUENCES.begin(), SEQUENCES.end(), [&](const std::string_view s) {return s.find(forward) != std::string_view::npos || s.find(backward) != std::string_view::npos;}))
            ++lost;
    }
    return lost;
}

double unique_ratio(const std::u32string_view text)
{
    return static_cast<double>(std::set<char32_t>(text.begin(), text.end()).size()) / static_cast<double>(std::max<std::size_t>(1, text.size()));
}

double entropy(const std::u32string_view text)
{
    std::vector<std::u32string_view> tokens;
    double bits = 0;

    if (text.empty()) return 0;
    for (std::size_t from = 0; from < text.size();) {
        const std::size_t to = std::min(text.find_first_of(U"-_ .", from), text.size());

        if (to > from) tokens.push_back(text.substr(from, to - from));
        from = to + 1;
    }
    if (tokens.size() > 1) {
        for (const std::u32string_view token: tokens)
            bits += is_word(token) ? 12 : static_cast<double>(token.size()) * std::log2(pool_size(token));
        bits += static_cast<double>(tokens.size() - 1) * 2;
    } else {
        bits = is_word(text) ? 12 + std::max(0.0, static_cast<double>(text.size()) - 5) : static_cast<double>(text.size()) * std::log2(pool_size(text));
    }
    if (unique_ratio(text) < 0.5) bits *= 0.6;
    bits -= static_cast<double>(sequence_loss(text)) * 5;
    return std::max(0.0, bits);
}

bool is_common(const std::u32string_view text)
{
    std::string low;

    for (const char32_t c: text)
        low.push_back(lower(c) < 0x80 ? static_cast<char>(lower(c)) : '\x01');
    std::string stripped = low;

    while (!stripped.empty() && !(std::islower(static_cast<unsigned char>(stripped.back())) || std::isdigit(static_cast<unsigned char>(stripped.back())))) stripped.pop_back();
    while (!stripped.empty() && std::isdigit(static_cast<unsigned char>(stripped.back()))) stripped.pop_back();
    const bool found = std::find(COMMON.begin(), COMMON.end(), low) != COMMON.end() || std::find(COMMON.begin(), COMMON.end(), stripped) != COMMON.end();

    xnote::crypto::memory::wipe(low.data(), low.size());
    xnote::crypto::memory::wipe(stripped.data(), stripped.size());
    return found;
}

} // namespace

xnote::vault::Strength xnote::vault::strength(const std::string_view password)
{
    std::u32string text = decode(password);
    xnote::vault::Strength out;
    double bits = entropy(text);

    if (is_common(text)) {
        out.issues.push_back("common");
        bits = std::min(bits, 10.0);
    }
    if (text.size() < 8) out.issues.push_back("short");
    if (unique_ratio(text) < 0.5) out.issues.push_back("repeats");
    if (sequence_loss(text) > 0) out.issues.push_back("sequence");
    if (!text.empty() && std::all_of(text.begin(), text.end(), is_letter)) out.issues.push_back("letters_only");
    out.score = bits < 28 ? 0 : bits < 40 ? 1 : bits < 60 ? 2 : bits < 80 ? 3 : 4;
    out.label = std::array<const char*, 5>{"very_weak", "weak", "fair", "strong", "excellent"}[static_cast<std::size_t>(out.score)];
    out.bits = std::round(bits * 10) / 10;
    xnote::crypto::memory::wipe(text.data(), text.size() * sizeof(char32_t));
    return out;
}
