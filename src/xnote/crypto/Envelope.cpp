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
##  @file Envelope.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/EnvelopeWriter.hpp"
#include "xnote/crypto/EnvelopeReader.hpp"
#include "xnote/crypto/CryptoType.hpp"
#include "xnote/crypto/Envelope.hpp"
#include <cstdint>
#include <limits>
#include <vector>
#include <string>
#include <span>

/* -------------------------------- sizes -------------------------------- */

std::uint64_t xnote::crypto::envelope::sealedSize(const std::uint64_t plain_size)
{
    const std::uint64_t records = plain_size == 0 ? 1 : (plain_size - 1) / xnote::crypto::CHUNK_SIZE + 1;
    const std::uint64_t overhead = xnote::crypto::NONCE_SIZE + xnote::crypto::TAG_SIZE;

    if (plain_size > std::numeric_limits<std::uint64_t>::max() / 2) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidSize, std::to_string(plain_size) + " bytes");
    return xnote::crypto::STREAM_ID_SIZE + records * overhead + plain_size;
}

std::uint64_t xnote::crypto::envelope::plainSize(const std::uint64_t sealed_size)
{
    const std::uint64_t overhead = xnote::crypto::NONCE_SIZE + xnote::crypto::TAG_SIZE;
    std::uint64_t body = 0;
    std::uint64_t rest = 0;

    if (sealed_size < xnote::crypto::STREAM_ID_SIZE + overhead) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoTruncated, std::to_string(sealed_size) + " bytes");
    body = sealed_size - xnote::crypto::STREAM_ID_SIZE;
    rest = body % xnote::crypto::RECORD_SIZE;
    if (rest == 0)
        return body / xnote::crypto::RECORD_SIZE * xnote::crypto::CHUNK_SIZE;
    if (rest < overhead) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoTruncated, std::to_string(sealed_size) + " bytes");
    return body / xnote::crypto::RECORD_SIZE * xnote::crypto::CHUNK_SIZE + rest - overhead;
}

/* ------------------------------- one shot ------------------------------ */

std::vector<std::uint8_t> xnote::crypto::envelope::seal(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> plain, const std::span<const std::uint8_t> aad)
{
    std::vector<std::uint8_t> sealed;
    xnote::crypto::EnvelopeWriter writer(key, aad, [&sealed](const std::span<const std::uint8_t> bytes) {sealed.insert(sealed.end(), bytes.begin(), bytes.end());});

    sealed.reserve(xnote::crypto::envelope::sealedSize(plain.size()));
    writer.write(plain);
    writer.finish();
    return sealed;
}

xnote::crypto::SecureBuffer xnote::crypto::envelope::open(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> sealed, const std::span<const std::uint8_t> aad)
{
    xnote::crypto::SecureBuffer plain;
    xnote::crypto::EnvelopeReader reader(key, aad, [&plain](const std::span<const std::uint8_t> bytes) {plain.append(bytes);});

    plain.reserve(xnote::crypto::envelope::plainSize(sealed.size()));
    reader.read(sealed);
    reader.finish();
    return plain;
}
