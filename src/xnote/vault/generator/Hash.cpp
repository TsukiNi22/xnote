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
##  @file Hash.cpp

File Description:
##  Chained hashes
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/vault/generator/Generator.hpp"
#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/crypto/Random.hpp"
#include "xnote/crypto/Kdf.hpp"
#include <openssl/evp.h>
#include <functional>
#include <algorithm>
#include <blake3.h>

namespace {

[[noreturn]] void invalid(const std::string& why)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultInvalidGenerator, why);
}

// OpenSSL name of a step, nullptr when it is not one of its digests
const char* evp_name(const std::string_view step)
{
    if (step == "sha256") return "SHA2-256";
    if (step == "sha384") return "SHA2-384";
    if (step == "sha512") return "SHA2-512";
    if (step == "sha3-256") return "SHA3-256";
    if (step == "sha3-512") return "SHA3-512";
    if (step == "blake2b") return "BLAKE2B-512";
    return nullptr;
}

std::vector<std::uint8_t> digest(const std::span<const std::uint8_t> input, const std::string& step)
{
    std::vector<std::uint8_t> out(EVP_MAX_MD_SIZE);
    std::size_t size = 0;

    if (step == "blake3") {
        blake3_hasher hasher;

        blake3_hasher_init(&hasher);
        blake3_hasher_update(&hasher, input.data(), input.size());
        out.resize(BLAKE3_OUT_LEN);
        blake3_hasher_finalize(&hasher, out.data(), out.size());
        xnote::crypto::memory::wipe(&hasher, sizeof(hasher));
        return out;
    }
    const char* name = evp_name(step);

    if (name == nullptr) invalid("unknown algorithm");
    if (EVP_Q_digest(nullptr, name, nullptr, input.data(), input.size(), out.data(), &size) != 1)
        throw utils::exception::ErrorException(utils::exception::ExternalCode::VaultCryptoFailure, name);
    out.resize(size);
    return out;
}

// PHC string of an Argon2id hash with a random 16 byte salt (m = 64 MiB, t = 3, p = 4)
std::string argon2id(const std::span<const std::uint8_t> input)
{
    const std::vector<std::uint8_t> salt = xnote::crypto::random::bytes(16);
    const xnote::crypto::SecureBuffer password = xnote::crypto::SecureBuffer::from(input);
    const xnote::crypto::SecureBuffer key = xnote::crypto::kdf::argon2id(password, salt, {}, 32);
    const std::function<std::string(std::span<const std::uint8_t>)> unpadded = [](const std::span<const std::uint8_t> bytes) {
        std::string text = xnote::vault::generator::encode(bytes, "base64");

        text.erase(text.find_last_not_of('=') + 1);
        return text;
    };

    return "$argon2id$v=19$m=65536,t=3,p=4$" + unpadded(salt) + "$" + unpadded(key.span());
}

} // namespace

std::string xnote::vault::generator::encode(const std::span<const std::uint8_t> bytes, const std::string_view format)
{
    std::string out;

    if (format == "hex") {
        constexpr std::string_view digits = "0123456789abcdef";

        for (const std::uint8_t byte: bytes) {
            out.push_back(digits[byte >> 4]);
            out.push_back(digits[byte & 0x0F]);
        }
    } else if (format == "base64") {
        out.resize(4 * ((bytes.size() + 2) / 3) + 1);
        out.resize(static_cast<std::size_t>(EVP_EncodeBlock(reinterpret_cast<unsigned char*>(out.data()), bytes.data(), static_cast<int>(bytes.size()))));
    } else if (format == "base32") {
        constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
        std::uint32_t pending = 0;
        unsigned bits = 0;

        for (const std::uint8_t byte: bytes) {
            pending = (pending << 8) | byte;
            for (bits += 8; bits >= 5; bits -= 5)
                out.push_back(alphabet[(pending >> (bits - 5)) & 0x1F]);
        }
        if (bits > 0) out.push_back(alphabet[(pending << (5 - bits)) & 0x1F]);
    } else {
        invalid("format must be hex, base64 or base32");
    }
    return out;
}

std::string xnote::vault::generator::hash(const std::span<const std::uint8_t> input, const std::vector<std::string>& steps, const std::string_view format)
{
    if (steps.empty() || steps.size() > 4) invalid("1 to 4 steps");
    if (steps.size() == 1 && steps.front() == "argon2id") return argon2id(input);
    std::vector<std::uint8_t> current = digest(input, steps.front());

    for (std::size_t i = 1; i < steps.size(); ++i)
        current = digest(current, steps[i]);
    return xnote::vault::generator::encode(current, format);
}
