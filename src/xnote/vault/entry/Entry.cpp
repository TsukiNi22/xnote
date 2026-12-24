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
##  @file Entry.cpp

File Description:
##  Vault entry: checks, masking and reveal
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/vault/audit/Strength.hpp"
#include "xnote/vault/entry/Entry.hpp"
#include "xnote/vault/entry/Doc.hpp"
#include "xnote/vault/totp/Totp.hpp"
#include <algorithm>
#include <yyjson.h>
#include <array>
#include <set>

#define XNOTE_VAULT_TITLE_MAX 200
#define XNOTE_VAULT_FIELDS_MAX 64
#define XNOTE_VAULT_KEY_MAX 64
#define XNOTE_VAULT_VALUE_MAX (64 << 10)

namespace {

using xnote::vault::Doc;

constexpr std::array<std::string_view, 10> TYPES = {"account", "totp", "apikey", "document", "ssh", "gpg", "seed", "card", "wifi", "note"};
// Field keys that are secret whatever the client says
constexpr std::array<std::string_view, 7> ALWAYS_SECRET = {"password", "private", "privatekey", "pin", "cvv", "seed", "phrase"};
constexpr std::array<std::string_view, 4> VERDICTS = {"masked", "len", "pw", "card"}; // added by redact, never stored

[[noreturn]] void invalid(const std::string& why)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultInvalidEntry, why);
}

Doc stored(const std::string_view data)
{
    std::optional<Doc> doc = Doc::parse(data);

    if (!doc) invalid("data must be a JSON object");
    return std::move(*doc);
}

bool is_secret(yyjson_mut_val* field)
{
    const std::optional<std::string_view> key = Doc::text(field, "key");

    return Doc::flag(field, "secret") || (key && std::find(ALWAYS_SECRET.begin(), ALWAYS_SECRET.end(), *key) != ALWAYS_SECRET.end());
}

yyjson_mut_val* find_field(yyjson_mut_val* root, const std::string_view key)
{
    yyjson_mut_val* fields = root == nullptr ? nullptr : Doc::member(root, "fields");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_mut_val* field = nullptr;

    if (!yyjson_mut_is_arr(fields)) return nullptr;
    yyjson_mut_arr_foreach(fields, index, count, field)
        if (yyjson_mut_is_obj(field) && Doc::text(field, "key") == key) return field;
    return nullptr;
}

// Code points of an UTF-8 text
std::size_t length_of(const std::string_view text)
{
    return static_cast<std::size_t>(std::count_if(text.begin(), text.end(), [](const char c) {return (static_cast<unsigned char>(c) & 0xC0) != 0x80;}));
}

bool luhn(const std::string_view digits)
{
    int sum = 0;

    if (digits.size() < 12) return false;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        int digit = digits[digits.size() - 1 - i] - '0';

        if (i % 2 == 1) digit = digit * 2 > 9 ? digit * 2 - 9 : digit * 2;
        sum += digit;
    }
    return sum % 10 == 0;
}

const char* brand(const std::string_view digits)
{
    if (digits.starts_with("4")) return "Visa";
    if (digits.size() > 1 && ((digits[0] == '5' && digits[1] >= '1' && digits[1] <= '5') || (digits[0] == '2' && digits[1] >= '2' && digits[1] <= '7'))) return "Mastercard";
    if (digits.starts_with("34") || digits.starts_with("37")) return "Amex";
    return "Card";
}

// The verdicts a masked field still shows: strength of a password, brand and checksum of a card number
void add_verdicts(yyjson_mut_doc* doc, yyjson_mut_val* field, const std::string_view value, const bool card)
{
    const std::optional<std::string_view> key = Doc::text(field, "key");

    if (key == "password") {
        const xnote::vault::Strength strength = xnote::vault::strength(value);
        yyjson_mut_val* pw = yyjson_mut_obj(doc);
        yyjson_mut_val* issues = yyjson_mut_arr(doc);

        for (const char* issue: strength.issues)
            (void)yyjson_mut_arr_add_str(doc, issues, issue);
        (void)yyjson_mut_obj_add_real(doc, pw, "bits", strength.bits);
        (void)yyjson_mut_obj_add_int(doc, pw, "score", strength.score);
        (void)yyjson_mut_obj_add_str(doc, pw, "label", strength.label);
        (void)yyjson_mut_obj_add_val(doc, pw, "issues", issues);
        Doc::set(doc, field, "pw", pw);
    } else if (card && key == "number") {
        std::string digits;
        yyjson_mut_val* out = yyjson_mut_obj(doc);

        std::copy_if(value.begin(), value.end(), std::back_inserter(digits), [](const char c) {return c >= '0' && c <= '9';});
        (void)yyjson_mut_obj_add_str(doc, out, "brand", brand(digits));
        (void)yyjson_mut_obj_add_bool(doc, out, "luhn", luhn(digits));
        Doc::set(doc, field, "card", out);
    }
}

void mask(yyjson_mut_doc* doc, yyjson_mut_val* object, const std::string_view key, const std::size_t length)
{
    Doc::set(doc, object, key, yyjson_mut_null(doc));
    Doc::set(doc, object, "masked", yyjson_mut_true(doc));
    Doc::set(doc, object, "len", yyjson_mut_uint(doc, length));
}

bool is_date(const std::string_view text)
{
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') return false;
    for (const std::size_t i: {0u, 1u, 2u, 3u, 5u, 6u, 8u, 9u})
        if (text[i] < '0' || text[i] > '9') return false;
    return true;
}

// An integer member in [low, high] when present and not null
void check_range(yyjson_mut_val* object, const char* key, const std::int64_t low, const std::int64_t high)
{
    yyjson_mut_val* value = Doc::member(object, key);

    if (value == nullptr || yyjson_mut_is_null(value)) return;
    if (!yyjson_mut_is_int(value) || yyjson_mut_get_sint(value) < low || yyjson_mut_get_sint(value) > high) invalid(std::string(key) + " is out of range");
}

void merge_field(yyjson_mut_doc* doc, yyjson_mut_val* field, yyjson_mut_val* previous)
{
    const bool masked = Doc::flag(field, "masked");

    for (const std::string_view name: VERDICTS)
        (void)yyjson_mut_obj_remove_keyn(field, name.data(), name.size());
    if (masked) {
        const std::string_view key = *Doc::text(field, "key");
        yyjson_mut_val* before = find_field(previous, key);
        const std::optional<std::string_view> value = before == nullptr ? std::nullopt : Doc::text(before, "value");

        if (!value) invalid("fields." + std::string(key) + " is masked but has no stored value");
        Doc::set(doc, field, "value", yyjson_mut_strncpy(doc, value->data(), value->size()));
        Doc::set(doc, field, "secret", yyjson_mut_true(doc)); // a kept secret cannot be turned into a clear field
    } else if (is_secret(field)) {
        Doc::set(doc, field, "secret", yyjson_mut_true(doc));
    }
    yyjson_mut_val* value = Doc::member(field, "value");

    if (value != nullptr && !yyjson_mut_is_null(value) && !yyjson_mut_is_str(value)) invalid("a field value must be a string");
    if (yyjson_mut_is_str(value) && yyjson_mut_get_len(value) > XNOTE_VAULT_VALUE_MAX) invalid("a field value is too long");
}

void merge_fields(yyjson_mut_doc* doc, yyjson_mut_val* root, yyjson_mut_val* previous)
{
    yyjson_mut_val* fields = Doc::member(root, "fields");
    std::set<std::string_view> keys;
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_mut_val* field = nullptr;

    if (fields == nullptr) return;
    if (!yyjson_mut_is_arr(fields) || yyjson_mut_arr_size(fields) > XNOTE_VAULT_FIELDS_MAX) invalid("fields must be an array of 64 fields at most");
    yyjson_mut_arr_foreach(fields, index, count, field) {
        const std::optional<std::string_view> key = yyjson_mut_is_obj(field) ? Doc::text(field, "key") : std::nullopt;

        if (!key || key->empty() || key->size() > XNOTE_VAULT_KEY_MAX || *key == "totp" || *key == "notes") invalid("every field needs its own key");
        if (!keys.insert(*key).second) invalid("two fields have the same key");
        merge_field(doc, field, previous);
    }
}

void merge_totp(yyjson_mut_doc* doc, yyjson_mut_val* root, yyjson_mut_val* previous)
{
    yyjson_mut_val* totp = Doc::member(root, "totp");

    if (totp == nullptr || yyjson_mut_is_null(totp)) return;
    if (!yyjson_mut_is_obj(totp)) invalid("totp must be an object");
    const bool masked = Doc::flag(totp, "masked");

    for (const std::string_view name: VERDICTS)
        (void)yyjson_mut_obj_remove_keyn(totp, name.data(), name.size());
    if (masked) {
        yyjson_mut_val* before = previous == nullptr ? nullptr : Doc::member(previous, "totp");
        const std::optional<std::string_view> seed = yyjson_mut_is_obj(before) ? Doc::text(before, "secret") : std::nullopt;

        if (!seed) invalid("totp is masked but has no stored seed");
        Doc::set(doc, totp, "secret", yyjson_mut_strncpy(doc, seed->data(), seed->size()));
    }
    const std::optional<std::string_view> seed = Doc::text(totp, "secret");
    const std::optional<std::string_view> algo = Doc::text(totp, "algo");

    if (!seed || !xnote::vault::totp::seed(*seed)) invalid("totp.secret must be a base32 seed");
    if (algo && !xnote::vault::totp::algorithm(*algo)) invalid("totp.algo must be SHA1, SHA256 or SHA512");
    check_range(totp, "digits", 6, 8);
    check_range(totp, "period", 15, 120);
}

void merge_notes(yyjson_mut_doc* doc, yyjson_mut_val* root, yyjson_mut_val* previous)
{
    const bool masked = Doc::flag(root, "noteMasked");

    (void)yyjson_mut_obj_remove_key(root, "noteMasked");
    if (!masked) return;
    yyjson_mut_val* before = previous == nullptr ? nullptr : Doc::member(previous, "notes");

    if (before == nullptr || yyjson_mut_is_null(before)) invalid("notes are masked but there is no stored note");
    Doc::set(doc, root, "notes", yyjson_mut_val_mut_copy(doc, before));
}

} // namespace

bool xnote::vault::entry::applies(const std::string_view mode, const std::string_view kind) // xstyle: ignore CPP-SINGLE-STATEMENT (no inline in a free function of the API)
{
    return mode == "vault" && kind == "entries";
}

std::string xnote::vault::entry::redact(const std::string_view data)
{
    const Doc doc = stored(data);
    yyjson_mut_val* root = doc.root();
    const bool card = Doc::text(root, "type") == "card";
    yyjson_mut_val* fields = Doc::member(root, "fields");
    yyjson_mut_val* totp = Doc::member(root, "totp");
    yyjson_mut_val* notes = Doc::member(root, "notes");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_mut_val* field = nullptr;

    if (yyjson_mut_is_arr(fields)) {
        yyjson_mut_arr_foreach(fields, index, count, field) {
            const std::optional<std::string_view> value = yyjson_mut_is_obj(field) ? Doc::text(field, "value") : std::nullopt;

            if (!value || value->empty() || !is_secret(field)) continue;
            const std::size_t length = length_of(*value);

            add_verdicts(doc.get(), field, *value, card);
            mask(doc.get(), field, "value", length);
        }
    }
    if (yyjson_mut_is_obj(totp)) {
        const std::optional<std::string_view> seed = Doc::text(totp, "secret");

        if (seed && !seed->empty()) mask(doc.get(), totp, "secret", length_of(*seed));
    }
    if (Doc::flag(root, "noteHidden") && notes != nullptr && !yyjson_mut_is_null(notes) && !(yyjson_mut_is_str(notes) && yyjson_mut_get_len(notes) == 0)) {
        Doc::set(doc.get(), root, "notes", yyjson_mut_null(doc.get()));
        Doc::set(doc.get(), root, "noteMasked", yyjson_mut_true(doc.get()));
    }
    return doc.write();
}

std::string xnote::vault::entry::merge(const std::string_view previous, const std::string_view incoming)
{
    const Doc before = previous.empty() ? Doc() : stored(previous);
    const Doc doc = stored(incoming);
    yyjson_mut_val* old = previous.empty() ? nullptr : before.root();
    yyjson_mut_val* root = doc.root();
    const std::optional<std::string_view> type = Doc::text(root, "type");
    const std::optional<std::string_view> title = Doc::text(root, "title");
    const std::optional<std::string_view> expires = Doc::text(root, "expires");

    if (!type || std::find(TYPES.begin(), TYPES.end(), *type) == TYPES.end()) invalid("type is unknown");
    if (!title || title->empty() || length_of(*title) > XNOTE_VAULT_TITLE_MAX) invalid("title is required, 200 characters at most");
    if (expires && !expires->empty() && !is_date(*expires)) invalid("expires must be YYYY-MM-DD");
    check_range(root, "rotateEvery", 0, 3650);
    merge_fields(doc.get(), root, old);
    merge_totp(doc.get(), root, old);
    merge_notes(doc.get(), root, old);
    return doc.write();
}

xnote::crypto::SecureBuffer xnote::vault::entry::reveal(const std::string_view data, const std::string_view field)
{
    const Doc doc = stored(data);
    yyjson_mut_val* root = doc.root();
    yyjson_mut_val* value = nullptr;

    if (field == "totp") {
        yyjson_mut_val* totp = Doc::member(root, "totp");

        value = yyjson_mut_is_obj(totp) ? Doc::member(totp, "secret") : nullptr;
    } else if (field == "notes") {
        value = Doc::member(root, "notes");
    } else {
        yyjson_mut_val* found = find_field(root, field);

        value = found == nullptr ? nullptr : Doc::member(found, "value");
    }
    if (value == nullptr || yyjson_mut_is_null(value)) throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultFieldNotFound);
    std::string other = yyjson_mut_is_str(value) ? std::string() : Doc::write(value);
    const std::string_view text = yyjson_mut_is_str(value) ? std::string_view(yyjson_mut_get_str(value), yyjson_mut_get_len(value)) : std::string_view(other);
    xnote::crypto::SecureBuffer out = xnote::crypto::SecureBuffer::from(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));

    xnote::crypto::memory::wipe(other.data(), other.size());
    return out;
}
