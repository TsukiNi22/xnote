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
##  @file EnvelopeWriter.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/EnvelopeWriter.hpp"
#include "xnote/crypto/Random.hpp"
#include "xnote/crypto/Aead.hpp"
#include <algorithm>
#include <cstdint>
#include <utility>
#include <string>
#include <span>

/* ------------------------------ lifecycle ------------------------------ */

xnote::crypto::EnvelopeWriter::EnvelopeWriter(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> aad, xnote::crypto::ByteSink sink)
    : _aad{aad.begin(), aad.end()}, _sink{std::move(sink)}
{
    if (key.size() != xnote::crypto::KEY_SIZE) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidKey, "key of " + std::to_string(key.size()) + " bytes");
    this->_key = key.clone();
    xnote::crypto::random::fill(this->_streamId);
    // AAD of a record: aad || stream id || index || last, the 9 last bytes rewritten per record
    this->_aad.insert(this->_aad.end(), this->_streamId.begin(), this->_streamId.end());
    this->_aad.resize(this->_aad.size() + 9);
}

xnote::crypto::EnvelopeWriter::~EnvelopeWriter() noexcept
{
    /* Nothing */ // the key and the pending chunk wipe themselves
}

/* -------------------------------- stream ------------------------------- */

void xnote::crypto::EnvelopeWriter::emit_(const bool last)
{
    const std::span<std::uint8_t> tail = std::span<std::uint8_t>(this->_aad).last(9);
    std::span<std::uint8_t> record;

    if (!this->_started) {
        this->_sink(this->_streamId);
        this->_started = true;
    }
    for (int i = 0; i < 8; i++)
        tail[i] = static_cast<std::uint8_t>(this->_index >> (56 - 8 * i));
    tail[8] = last ? 1 : 0;
    this->_record.resize(xnote::crypto::NONCE_SIZE + this->_chunk.size() + xnote::crypto::TAG_SIZE);
    record = this->_record;
    xnote::crypto::random::fill(record.first<xnote::crypto::NONCE_SIZE>());
    xnote::crypto::aead::encrypt(this->_key, record.first<xnote::crypto::NONCE_SIZE>(), this->_aad, this->_chunk.span(), record.subspan(xnote::crypto::NONCE_SIZE, this->_chunk.size()), record.last<xnote::crypto::TAG_SIZE>());
    this->_chunk.resize(0);
    this->_index++;
    this->_sink(this->_record);
}

void xnote::crypto::EnvelopeWriter::write(std::span<const std::uint8_t> plain)
{
    if (this->_finished) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidState, "write after finish");
    while (!plain.empty()) {
        // A full chunk goes out only once more bytes come: then it is not the last one
        if (this->_chunk.size() == xnote::crypto::CHUNK_SIZE)
            this->emit_(false);
        const std::size_t take = std::min(xnote::crypto::CHUNK_SIZE - this->_chunk.size(), plain.size());

        this->_chunk.reserve(std::min(xnote::crypto::CHUNK_SIZE, this->_chunk.size() + plain.size())); // small streams hold small pages
        this->_chunk.append(plain.first(take));
        plain = plain.subspan(take);
        this->_written += take;
    }
}

void xnote::crypto::EnvelopeWriter::finish(void)
{
    if (this->_finished) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidState, "finish called twice");
    this->_finished = true;
    this->emit_(true);
    this->_chunk.clear();
}
