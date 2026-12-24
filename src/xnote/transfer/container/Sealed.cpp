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
##  @file Sealed.cpp

File Description:
##  Seal and unseal of the protected file
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/container/Sealed.hpp"
#include "xnote/crypto/EnvelopeReader.hpp" // xnote::crypto::EnvelopeReader
#include "xnote/crypto/EnvelopeWriter.hpp" // xnote::crypto::EnvelopeWriter
#include "xnote/crypto/Random.hpp"         // xnote::crypto::random
#include "xnote/crypto/Kdf.hpp"            // xnote::crypto::kdf
#include <algorithm>                       // std::equal
#include <array>                           // std::array

using utils::exception::ExternalCode;
using utils::exception::ErrorException;

namespace {
constexpr std::array<std::uint8_t, 8> MAGIC = {'X', 'N', 'O', 'T', 'E', 'N', 'C', 1};
constexpr std::size_t HEADER = MAGIC.size() + xnote::crypto::SALT_SIZE + 12; // magic, salt, memory, iterations, lanes

void put32(std::vector<std::uint8_t>& out, const std::uint32_t value)
{
    for (int shift = 0; shift < 32; shift += 8)
        out.push_back(static_cast<std::uint8_t>(value >> shift));
}

std::uint32_t get32(const std::span<const std::uint8_t> bytes, const std::size_t at)
{
    std::uint32_t value = 0;

    for (int i = 3; i >= 0; i--)
        value = (value << 8) | bytes[at + i];
    return value;
}
} // namespace

bool xnote::transfer::container::isSealed(const std::span<const std::uint8_t> bytes)
{
    if (bytes.size() <= HEADER) return false;
    return std::equal(MAGIC.begin(), MAGIC.end(), bytes.begin());
}

std::vector<std::uint8_t> xnote::transfer::container::seal(const std::span<const std::uint8_t> plain, const xnote::crypto::SecureBuffer& password, const xnote::crypto::Argon2Params& params)
{
    const std::vector<std::uint8_t> salt = xnote::crypto::random::bytes(xnote::crypto::SALT_SIZE);
    std::vector<std::uint8_t> out(MAGIC.begin(), MAGIC.end());

    out.insert(out.end(), salt.begin(), salt.end());
    put32(out, params.memory);
    put32(out, params.iterations);
    put32(out, params.lanes);
    const xnote::crypto::SecureBuffer key = xnote::crypto::kdf::argon2id(password, salt, params);
    const std::vector<std::uint8_t> header = out;
    xnote::crypto::EnvelopeWriter writer(key, header, [&out](const std::span<const std::uint8_t> bytes) {out.insert(out.end(), bytes.begin(), bytes.end());});

    writer.write(plain);
    writer.finish();
    return out;
}

xnote::crypto::SecureBuffer xnote::transfer::container::unseal(const std::span<const std::uint8_t> bytes, const xnote::crypto::SecureBuffer& password)
{
    if (!xnote::transfer::container::isSealed(bytes)) throw ErrorException(ExternalCode::TransferInvalidFile, "not an encrypted xnote file");
    const std::size_t at = MAGIC.size() + xnote::crypto::SALT_SIZE;
    const xnote::crypto::Argon2Params params = {get32(bytes, at), get32(bytes, at + 4), get32(bytes, at + 8)};

    xnote::crypto::kdf::check(params); // the parameters come from the file
    const xnote::crypto::SecureBuffer key = xnote::crypto::kdf::argon2id(password, bytes.subspan(MAGIC.size(), xnote::crypto::SALT_SIZE), params);
    xnote::crypto::SecureBuffer plain;

    plain.reserve(bytes.size());
    try {
        xnote::crypto::EnvelopeReader reader(key, bytes.first(HEADER), [&plain](const std::span<const std::uint8_t> piece) {plain.append(piece);});

        reader.read(bytes.subspan(HEADER));
        reader.finish();
    } catch (const utils::exception::IException& error) {
        throw ErrorException(ExternalCode::TransferWrongPassword, "the content could not be opened");
    }
    return plain;
}
