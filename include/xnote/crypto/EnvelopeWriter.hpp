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
##  @file EnvelopeWriter.hpp

File Description:
##  Streaming writer of the chunked envelope
\**************************************************************/

#ifndef ENVELOPEWRITER_H
    #define ENVELOPEWRITER_H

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

// Seals a stream of any size (format in Envelope.hpp) with at most one chunk of plain text held: the sink gets the
// stream id, then each record once the next byte (or finish) tells whether it is the last one
class EnvelopeWriter {
    private:
        xnote::crypto::SecureBuffer _key; // clone of the key of the caller
        std::vector<std::uint8_t> _aad;
        xnote::crypto::ByteSink _sink;
        std::array<std::uint8_t, xnote::crypto::STREAM_ID_SIZE> _streamId{};
        xnote::crypto::SecureBuffer _chunk; // pending plain text (CHUNK_SIZE at most)
        std::vector<std::uint8_t> _record; // output of one record, reused
        std::uint64_t _index = 0; // next record
        std::uint64_t _written = 0; // plain bytes given to write()
        bool _started = false; // stream id sent
        bool _finished = false;

        // ---------- Pre-Function -------- //
        void emit_(const bool last); // seal _chunk as record _index and send it

    public:
        // ---------- Pre-Function -------- //
        _hot void write(const std::span<const std::uint8_t> plain); // CryptoInvalidState after finish
        _hot void finish(void); // last record (an empty one for an empty stream); CryptoInvalidState when called twice

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline std::uint64_t getWritten(void) const {return this->_written;};
        _cold _nodiscard inline bool isFinished(void) const          {return this->_finished;};

        // ------------ Operator ---------- //
        EnvelopeWriter& operator=(const EnvelopeWriter& other) = delete;
        EnvelopeWriter& operator=(EnvelopeWriter&& other) = delete;

        // ---------- Constructor --------- //
        EnvelopeWriter(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> aad, xnote::crypto::ByteSink sink); // CryptoInvalidKey

        EnvelopeWriter(const EnvelopeWriter& other) = delete;
        EnvelopeWriter(EnvelopeWriter&& other) = delete;

        // ----------- Destructor --------- //
        ~EnvelopeWriter() noexcept; // no implicit finish: an unfinished stream never opens
};

} // namespace end
#endif /* ENVELOPEWRITER_H */
