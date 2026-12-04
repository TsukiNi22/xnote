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
##  @file Envelope.hpp

File Description:
##  Chunked AES-256-GCM envelope: format, sizes and one shot seal / open
\**************************************************************/

#ifndef ENVELOPE_H
    #define ENVELOPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>  // _hot, _nodiscard
    #include "SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include <cstdint>          // std::uint8_t, std::uint64_t
    #include <vector>           // std::vector
    #include <span>             // std::span

namespace xnote::crypto::envelope { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// Chunked AES-256-GCM stream (sealed base body, blobs):
//   stream id (16 random bytes) || record 0 || ... || record n
//   record i = nonce (12, random) || cipher (CHUNK_SIZE bytes, the last one 0 to CHUNK_SIZE) || tag (16)
//   AAD of record i = aad of the caller || stream id || i (u64 big endian) || last (1 byte: 0 or 1)
// Reorder, swap (other stream, other position) and truncation (at a record or inside one) fail the tag of a record.
// Streaming: EnvelopeWriter and EnvelopeReader; one shot below.
_hot _nodiscard std::uint64_t sealedSize(const std::uint64_t plain_size); // size of the stream of plain_size bytes
_hot _nodiscard std::uint64_t plainSize(const std::uint64_t sealed_size); // inverse (CryptoTruncated when no stream has this size)
_hot _nodiscard std::vector<std::uint8_t> seal(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> plain, const std::span<const std::uint8_t> aad = {});
_hot _nodiscard xnote::crypto::SecureBuffer open(const xnote::crypto::SecureBuffer& key, const std::span<const std::uint8_t> sealed, const std::span<const std::uint8_t> aad = {}); // CryptoTruncated, CryptoAuthFailed

} // namespace end
#endif /* ENVELOPE_H */
