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
##  @file EnvelopeReader.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/EnvelopeReader.hpp"
#include "xnote/crypto/Aead.hpp"
#include <algorithm>
#include <cstdint>
#include <utility>
#include <string>
#include <span>

/* ------------------------------ lifecycle ------------------------------ */

xnote::crypto::EnvelopeReader::EnvelopeReader(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> aad, xnote::crypto::ByteSink sink)
    : _aad{aad.begin(), aad.end()}, _sink{std::move(sink)}
{
    if (key.size() != xnote::crypto::KEY_SIZE) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidKey, "key of " + std::to_string(key.size()) + " bytes");
    this->_key = key.clone();
    // AAD of a record: aad || stream id || index || last, filled once the stream id is read
    this->_aad.resize(this->_aad.size() + xnote::crypto::STREAM_ID_SIZE + 9);
}

xnote::crypto::EnvelopeReader::~EnvelopeReader() noexcept
{
    /* Nothing */ // the key and the plain text wipe themselves, _record holds sealed bytes only
}

/* -------------------------------- stream ------------------------------- */

void xnote::crypto::EnvelopeReader::open_(const bool last)
{
    const std::span<std::uint8_t> tail = std::span<std::uint8_t>(this->_aad).last(9);
    const std::span<const std::uint8_t> record = this->_record;
    const std::size_t size = record.size() - xnote::crypto::NONCE_SIZE - xnote::crypto::TAG_SIZE;

    for (int i = 0; i < 8; i++)
        tail[i] = static_cast<std::uint8_t>(this->_index >> (56 - 8 * i));
    tail[8] = last ? 1 : 0;
    this->_plain.resize(size);
    try {
        xnote::crypto::aead::decrypt(this->_key, record.first<xnote::crypto::NONCE_SIZE>(), this->_aad, record.subspan(xnote::crypto::NONCE_SIZE, size), record.last<xnote::crypto::TAG_SIZE>(), this->_plain.span());
    } catch (...) {
        this->_failed = true;
        throw;
    }
    this->_index++;
    this->_read += size;
    this->_record.clear();
    try {
        this->_sink(this->_plain.span());
    } catch (...) {
        this->_plain.resize(0);
        throw;
    }
    this->_plain.resize(0);
}

void xnote::crypto::EnvelopeReader::read(std::span<const std::uint8_t> sealed)
{
    if (this->_finished || this->_failed) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidState, "read after finish or failure");
    if (this->_idSize < xnote::crypto::STREAM_ID_SIZE) {
        const std::size_t take = std::min(xnote::crypto::STREAM_ID_SIZE - this->_idSize, sealed.size());

        std::copy(sealed.begin(), sealed.begin() + static_cast<std::ptrdiff_t>(take), this->_streamId.begin() + static_cast<std::ptrdiff_t>(this->_idSize));
        this->_idSize += take;
        sealed = sealed.subspan(take);
        if (this->_idSize == xnote::crypto::STREAM_ID_SIZE)
            std::copy(this->_streamId.begin(), this->_streamId.end(), this->_aad.end() - xnote::crypto::STREAM_ID_SIZE - 9);
    }
    while (!sealed.empty()) {
        // A full record is opened once more bytes come: then it is not the last one
        if (this->_record.size() == xnote::crypto::RECORD_SIZE)
            this->open_(false);
        const std::size_t take = std::min(xnote::crypto::RECORD_SIZE - this->_record.size(), sealed.size());

        this->_record.insert(this->_record.end(), sealed.begin(), sealed.begin() + static_cast<std::ptrdiff_t>(take));
        sealed = sealed.subspan(take);
    }
}

void xnote::crypto::EnvelopeReader::finish(void)
{
    if (this->_finished || this->_failed) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidState, "finish after finish or failure");
    if (this->_idSize < xnote::crypto::STREAM_ID_SIZE || this->_record.size() < xnote::crypto::NONCE_SIZE + xnote::crypto::TAG_SIZE) _unlikely {
        this->_failed = true;
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoTruncated, "record " + std::to_string(this->_index));
    }
    this->open_(true);
    this->_finished = true;
}
