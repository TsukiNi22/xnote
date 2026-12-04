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
##  @file EnvelopeReader.hpp

File Description:
##  Streaming reader of the chunked envelope
\**************************************************************/

#ifndef ENVELOPEREADER_H
    #define ENVELOPEREADER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>  // _hot, _nodiscard
    #include "SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include "CryptoType.hpp"   // xnote::crypto::ByteSink, xnote::crypto::STREAM_ID_SIZE
    #include <cstdint>          // std::uint8_t, std::uint64_t
    #include <vector>           // std::vector
    #include <array>            // std::array
    #include <span>             // std::span

namespace xnote::crypto { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Opens a stream of EnvelopeWriter fed in pieces of any size: each record is checked before its plain text goes to the
// sink (a span of a SecureBuffer, wiped after the call). The stream is only valid once finish() returns: on an
// exception the caller drops everything the sink got
class EnvelopeReader {
    private:
        xnote::crypto::SecureBuffer _key; // clone of the key of the caller
        std::vector<std::uint8_t> _aad;
        xnote::crypto::ByteSink _sink;
        std::array<std::uint8_t, xnote::crypto::STREAM_ID_SIZE> _streamId{};
        std::size_t _idSize = 0; // bytes of the stream id received
        std::vector<std::uint8_t> _record; // pending sealed bytes (one record + 1 byte at most)
        xnote::crypto::SecureBuffer _plain; // plain text of one record
        std::uint64_t _index = 0; // next record
        std::uint64_t _read = 0; // plain bytes given to the sink
        bool _finished = false;
        bool _failed = false; // a record failed: every later call throws

        // ---------- Pre-Function -------- //
        void open_(const bool last); // check and open the pending record as record _index, send its plain text

    public:
        // ---------- Pre-Function -------- //
        _hot void read(const std::span<const std::uint8_t> sealed); // CryptoAuthFailed, CryptoInvalidState
        _hot void finish(void); // the pending record is the last one: CryptoTruncated, CryptoAuthFailed

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline std::uint64_t getRead(void) const {return this->_read;};
        _cold _nodiscard inline bool isFinished(void) const       {return this->_finished;};

        // ------------ Operator ---------- //
        EnvelopeReader& operator=(const EnvelopeReader& other) = delete;
        EnvelopeReader& operator=(EnvelopeReader&& other) = delete;

        // ---------- Constructor --------- //
        EnvelopeReader(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> aad, xnote::crypto::ByteSink sink); // CryptoInvalidKey

        EnvelopeReader(const EnvelopeReader& other) = delete;
        EnvelopeReader(EnvelopeReader&& other) = delete;

        // ----------- Destructor --------- //
        ~EnvelopeReader() noexcept; // wipe the pending bytes
};

} // namespace end
#endif /* ENVELOPEREADER_H */
