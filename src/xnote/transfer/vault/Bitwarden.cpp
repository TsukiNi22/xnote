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
##  @file Bitwarden.cpp

File Description:
##  Bitwarden JSON, plain and encrypted
\**************************************************************/

#define _Exception
#define _SManip
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/vault/Formats.hpp"
#include "xnote/crypto/Random.hpp" // xnote::crypto::random
#include "xnote/crypto/Kdf.hpp"    // xnote::crypto::kdf::argon2id
#include <openssl/crypto.h>        // CRYPTO_memcmp
#include <openssl/hmac.h>          // HMAC
#include <openssl/evp.h>           // EVP_CIPHER_CTX, PKCS5_PBKDF2_HMAC
#include <algorithm>               // std::min
#include <memory>                  // std::unique_ptr
#include <array>                   // std::array

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::transfer::vault::Item;
using xnote::crypto::SecureBuffer;
using xnote::json::Doc;
using xnote::transfer::vault::Field;
using xnote::transfer::vault::jsonText;
using xnote::transfer::vault::jsonList;
using xnote::transfer::vault::jsonPut;
using xnote::transfer::vault::parseJson;
using xnote::transfer::vault::totpSeed;

// The formats of Bitwarden, from its public export documentation and clients: the password protected export is two
// EncString "2.iv|cipher|mac" (AES-256-CBC, HMAC-SHA256 over iv || cipher) under a key derived from the password
// (PBKDF2-SHA256 or Argon2id) and stretched with HKDF-Expand
namespace {
constexpr std::uint32_t ITERATIONS = 600000;
constexpr std::uint32_t ITERATIONS_MAX = 5000000;

struct Keys {
    SecureBuffer enc;
    SecureBuffer mac;
};

std::string base64(const std::span<const std::uint8_t> bytes)
{
    std::string out(((bytes.size() + 2) / 3) * 4 + 1, '\0');
    const int size = EVP_EncodeBlock(reinterpret_cast<unsigned char*>(out.data()), bytes.data(), static_cast<int>(bytes.size()));

    out.resize(static_cast<std::size_t>(size));
    return out;
}

// The parts of an EncString (no secret): a damaged one fails the MAC check which follows
std::vector<std::uint8_t> unbase64(const std::string_view text)
{
    const std::string raw = utils::smanip::codec::Base64Codec().decode(std::string(text));

    return {raw.begin(), raw.end()};
}

// HKDF-Expand of 32 bytes: one HMAC block over info || 0x01
SecureBuffer expand(const SecureBuffer& key, const std::string& info)
{
    SecureBuffer out(32);
    const std::string block = info + '\x01';

    if (HMAC(EVP_sha256(), key.data(), static_cast<int>(key.size()), reinterpret_cast<const unsigned char*>(block.data()), block.size(), out.data(), nullptr) == nullptr)
        throw ErrorException(ExternalCode::TransferFailure, "HMAC");
    return out;
}

Keys derive(const SecureBuffer& password, const std::string& salt, const int kdf, const std::uint32_t iterations, const std::uint32_t memory, const std::uint32_t lanes)
{
    SecureBuffer key(32);

    if (iterations == 0 || iterations > ITERATIONS_MAX) throw ErrorException(ExternalCode::TransferInvalidFile, "Bitwarden: KDF parameters");
    if (kdf == 0) {
        if (PKCS5_PBKDF2_HMAC(reinterpret_cast<const char*>(password.data()), static_cast<int>(password.size()), reinterpret_cast<const unsigned char*>(salt.data()), static_cast<int>(salt.size()),
            static_cast<int>(iterations), EVP_sha256(), 32, key.data()) != 1) throw ErrorException(ExternalCode::TransferFailure, "PBKDF2");
    } else {
        std::array<std::uint8_t, 32> hashed = {};
        const xnote::crypto::Argon2Params params = {memory * 1024, iterations, lanes};

        if (memory > 1024 || EVP_Digest(salt.data(), salt.size(), hashed.data(), nullptr, EVP_sha256(), nullptr) != 1) throw ErrorException(ExternalCode::TransferInvalidFile, "Bitwarden: KDF parameters");
        xnote::crypto::kdf::check(params);
        key = xnote::crypto::kdf::argon2id(password, hashed, params);
    }
    return {expand(key, "enc"), expand(key, "mac")};
}

std::array<std::uint8_t, 32> tag_of(const Keys& keys, const std::span<const std::uint8_t> iv, const std::span<const std::uint8_t> cipher)
{
    std::vector<std::uint8_t> both(iv.begin(), iv.end());
    std::array<std::uint8_t, 32> tag = {};

    both.insert(both.end(), cipher.begin(), cipher.end());
    if (HMAC(EVP_sha256(), keys.mac.data(), 32, both.data(), both.size(), tag.data(), nullptr) == nullptr) throw ErrorException(ExternalCode::TransferFailure, "HMAC");
    return tag;
}

std::string encrypt(const Keys& keys, const std::string_view plain)
{
    const std::vector<std::uint8_t> iv = xnote::crypto::random::bytes(16);
    const std::unique_ptr<EVP_CIPHER_CTX, void (*)(EVP_CIPHER_CTX*)> ctx(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    std::vector<std::uint8_t> cipher(plain.size() + 32);
    int done = 0;
    int last = 0;

    if (ctx == nullptr || EVP_EncryptInit_ex(ctx.get(), EVP_aes_256_cbc(), nullptr, keys.enc.data(), iv.data()) != 1
        || EVP_EncryptUpdate(ctx.get(), cipher.data(), &done, reinterpret_cast<const unsigned char*>(plain.data()), static_cast<int>(plain.size())) != 1
        || EVP_EncryptFinal_ex(ctx.get(), cipher.data() + done, &last) != 1) throw ErrorException(ExternalCode::TransferFailure, "AES");
    cipher.resize(static_cast<std::size_t>(done + last));
    return "2." + base64(iv) + "|" + base64(cipher) + "|" + base64(tag_of(keys, iv, cipher));
}

SecureBuffer decrypt(const Keys& keys, const std::string_view sealed)
{
    const std::size_t first = sealed.find('|');
    const std::size_t second = first == std::string_view::npos ? first : sealed.find('|', first + 1);

    if (!sealed.starts_with("2.") || second == std::string_view::npos) throw ErrorException(ExternalCode::TransferUnsupported, "Bitwarden: this encryption type");
    const std::vector<std::uint8_t> iv = unbase64(sealed.substr(2, first - 2));
    const std::vector<std::uint8_t> cipher = unbase64(sealed.substr(first + 1, second - first - 1));
    const std::vector<std::uint8_t> mac = unbase64(sealed.substr(second + 1));
    const std::array<std::uint8_t, 32> tag = tag_of(keys, iv, cipher);

    if (mac.size() != 32 || iv.size() != 16 || CRYPTO_memcmp(mac.data(), tag.data(), 32) != 0) throw ErrorException(ExternalCode::TransferWrongPassword, "Bitwarden");
    const std::unique_ptr<EVP_CIPHER_CTX, void (*)(EVP_CIPHER_CTX*)> ctx(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    SecureBuffer plain(cipher.size() + 16);
    int done = 0;
    int last = 0;

    if (ctx == nullptr || EVP_DecryptInit_ex(ctx.get(), EVP_aes_256_cbc(), nullptr, keys.enc.data(), iv.data()) != 1
        || EVP_DecryptUpdate(ctx.get(), plain.data(), &done, cipher.data(), static_cast<int>(cipher.size())) != 1
        || EVP_DecryptFinal_ex(ctx.get(), plain.data() + done, &last) != 1) throw ErrorException(ExternalCode::TransferWrongPassword, "Bitwarden");
    plain.resize(static_cast<std::size_t>(done + last));
    return plain;
}

std::uint32_t number(yyjson_mut_val* root, const char* key, const std::uint32_t fallback)
{
    yyjson_mut_val* value = Doc::member(root, key);

    return yyjson_mut_is_uint(value) ? static_cast<std::uint32_t>(std::min<std::uint64_t>(yyjson_mut_get_uint(value), 0xFFFFFFFF)) : fallback;
}

std::vector<Item> read_clear(const std::string_view text)
{
    const Doc doc = parseJson(text, "Bitwarden");
    yyjson_mut_val* root = doc.root();
    std::vector<std::pair<std::string, std::string>> folders;
    std::vector<Item> items;

    if (Doc::member(root, "items") == nullptr) throw ErrorException(ExternalCode::TransferInvalidFile, "Bitwarden: no items");
    for (yyjson_mut_val* folder: jsonList(root, "folders"))
        folders.push_back({jsonText(folder, "id"), jsonText(folder, "name")});
    for (yyjson_mut_val* entry: jsonList(root, "items")) {
        yyjson_mut_val* login = Doc::member(entry, "login");
        yyjson_mut_val* card = Doc::member(entry, "card");
        const std::string type = jsonText(entry, "type");
        Item item;

        item.type = type == "2" ? "note" : type == "3" ? "card" : "account";
        item.title = jsonText(entry, "name");
        item.notes = jsonText(entry, "notes");
        for (const auto &[id, name]: folders)
            if (id == jsonText(entry, "folderId")) item.folder = name;
        item.user = jsonText(login, "username");
        item.password = jsonText(login, "password");
        item.totp = totpSeed(jsonText(login, "totp"));
        for (yyjson_mut_val* uri: jsonList(login, "uris")) {
            if (item.url.empty()) item.url = jsonText(uri, "uri");
            else item.fields.push_back({"URL", jsonText(uri, "uri"), false});
        }
        for (const char* name: {"cardholderName", "number", "expMonth", "expYear", "code"})
            if (!jsonText(card, name).empty()) item.fields.push_back({name, jsonText(card, name), std::string_view(name) == "code" || std::string_view(name) == "number"});
        for (yyjson_mut_val* field: jsonList(entry, "fields"))
            item.fields.push_back({jsonText(field, "name"), jsonText(field, "value"), jsonText(field, "type") == "1"});
        items.push_back(std::move(item));
    }
    return items;
}

std::string write_clear(const std::vector<Item>& items)
{
    const Doc doc = parseJson("{\"encrypted\":false}", "Bitwarden");
    yyjson_mut_doc* d = doc.get();
    yyjson_mut_val* root = doc.root();
    yyjson_mut_val* folders = yyjson_mut_obj_add_arr(d, root, "folders");
    yyjson_mut_val* list = yyjson_mut_obj_add_arr(d, root, "items");
    std::vector<std::string> names;

    for (const Item& item: items) {
        yyjson_mut_val* entry = yyjson_mut_arr_add_obj(d, list);
        const bool note = item.type == "note";

        yyjson_mut_obj_add_int(d, entry, "type", note ? 2 : 1);
        jsonPut(d, entry, "name", item.title);
        jsonPut(d, entry, "notes", item.notes);
        if (!item.folder.empty()) {
            std::size_t at = 0;

            while (at < names.size() && names[at] != item.folder)
                at++;
            if (at == names.size()) {
                yyjson_mut_val* folder = yyjson_mut_arr_add_obj(d, folders);

                names.push_back(item.folder);
                jsonPut(d, folder, "id", "folder-" + std::to_string(at));
                jsonPut(d, folder, "name", item.folder);
            }
            jsonPut(d, entry, "folderId", "folder-" + std::to_string(at));
        }
        yyjson_mut_val* fields = yyjson_mut_obj_add_arr(d, entry, "fields");

        for (const Field& field: item.fields) {
            yyjson_mut_val* one = yyjson_mut_arr_add_obj(d, fields);

            jsonPut(d, one, "name", field.label);
            jsonPut(d, one, "value", field.value);
            yyjson_mut_obj_add_int(d, one, "type", field.secret ? 1 : 0);
        }
        if (note) {
            yyjson_mut_val* secure = yyjson_mut_obj_add_obj(d, entry, "secureNote");

            yyjson_mut_obj_add_int(d, secure, "type", 0);
            continue;
        }
        yyjson_mut_val* login = yyjson_mut_obj_add_obj(d, entry, "login");
        yyjson_mut_val* uris = yyjson_mut_obj_add_arr(d, login, "uris");

        jsonPut(d, login, "username", item.user);
        jsonPut(d, login, "password", item.password);
        jsonPut(d, login, "totp", item.totp);
        if (!item.url.empty()) jsonPut(d, yyjson_mut_arr_add_obj(d, uris), "uri", item.url);
    }
    return doc.write();
}
} // namespace

bool xnote::transfer::vault::bitwarden::isEncrypted(const std::string_view text)
{
    const std::optional<Doc> doc = Doc::parse(text);

    return doc && Doc::flag(doc->root(), "encrypted");
}

std::vector<Item> xnote::transfer::vault::bitwarden::read(const std::string_view text, const SecureBuffer* password)
{
    const Doc doc = parseJson(text, "Bitwarden");
    yyjson_mut_val* root = doc.root();

    if (!Doc::flag(root, "encrypted")) return read_clear(text);
    if (!Doc::flag(root, "passwordProtected")) throw ErrorException(ExternalCode::TransferUnsupported, "Bitwarden: an account restricted export cannot be opened");
    if (password == nullptr || password->empty()) throw ErrorException(ExternalCode::TransferPasswordRequired);
    const Keys keys = derive(*password, jsonText(root, "salt"), static_cast<int>(number(root, "kdfType", 0)), number(root, "kdfIterations", 0), number(root, "kdfMemory", 0), number(root, "kdfParallelism", 1));

    (void)decrypt(keys, jsonText(root, "encKeyValidation_DO_NOT_EDIT"));
    const SecureBuffer plain = decrypt(keys, jsonText(root, "data"));

    return read_clear({reinterpret_cast<const char*>(plain.data()), plain.size()});
}

std::string xnote::transfer::vault::bitwarden::write(const std::vector<Item>& items, const SecureBuffer* password)
{
    const std::string clear = write_clear(items);

    if (password == nullptr || password->empty()) return clear;
    const std::string salt = base64(xnote::crypto::random::bytes(16));
    const Keys keys = derive(*password, salt, 0, ITERATIONS, 0, 1);
    const Doc doc = parseJson("{\"encrypted\":true,\"passwordProtected\":true,\"kdfType\":0}", "Bitwarden");
    yyjson_mut_doc* d = doc.get();

    jsonPut(d, doc.root(), "salt", salt);
    yyjson_mut_obj_add_uint(d, doc.root(), "kdfIterations", ITERATIONS);
    jsonPut(d, doc.root(), "encKeyValidation_DO_NOT_EDIT", encrypt(keys, base64(xnote::crypto::random::bytes(16))));
    jsonPut(d, doc.root(), "data", encrypt(keys, clear));
    return doc.write();
}
