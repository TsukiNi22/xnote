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
##  @file Format.hpp

File Description:
##  Byte layout of a sealed base: header, checks, AADs, padding
\**************************************************************/

#ifndef FORMAT_H
    #define FORMAT_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>  // _cold, _hot, _nodiscard
    #include "SealedType.hpp"   // xnote::storage::sealed::Header, xnote::storage::sealed::Counter
    #include <optional>         // std::optional
    #include <cstdint>          // std::uint8_t, std::uint64_t
    #include <cstddef>          // std::size_t
    #include <vector>           // std::vector
    #include <array>            // std::array
    #include <span>             // std::span

namespace xnote::storage::sealed::format { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

/* header */
_cold _nodiscard std::size_t headerSize(const std::span<const std::uint8_t, xnote::storage::sealed::HEADER_BODY_OFFSET> prefix); // 44 + H from the first 44 bytes (StorageBaseInvalid, StorageSchemaTooNew)
_cold _nodiscard xnote::storage::sealed::Header parse(const std::span<const std::uint8_t> bytes, const std::uint64_t file_size); // every limit of the format, the header check, the sizes against the file size (StorageBaseInvalid, StorageSchemaTooNew)
_cold _nodiscard std::vector<std::uint8_t> serialize(const xnote::storage::sealed::Header& header); // the bytes before region 0, counter and check included (StorageInvalidSpec on a field over its limit)
_hot _nodiscard std::array<std::uint8_t, xnote::storage::sealed::CHECK_SIZE> headerCheck(const std::span<const std::uint8_t> header); // keyless: catches damage, not an attacker
/* counter */
_hot _nodiscard std::optional<xnote::storage::sealed::Counter> readCounter(const std::span<const std::uint8_t> header, const std::span<const std::uint8_t> file_id); // the valid record with the higher seq, nullopt when both are damaged
_hot _nodiscard std::array<std::uint8_t, xnote::storage::sealed::COUNTER_RECORD_SIZE> counterRecord(const xnote::storage::sealed::Counter& counter, const std::span<const std::uint8_t> file_id);
_hot _nodiscard inline std::size_t counterOffset(const xnote::storage::sealed::Counter& next) {return xnote::storage::sealed::COUNTER_OFFSET + (next.seq % 2) * xnote::storage::sealed::COUNTER_RECORD_SIZE;}; // offset of the record the next write goes to (A or B, by seq)
/* authenticated data */
_hot _nodiscard std::vector<std::uint8_t> binding(const xnote::storage::sealed::Header& header); // magic, version, file id, salt, Argon2id parameters
_hot _nodiscard std::vector<std::uint8_t> slotAad(const xnote::storage::sealed::Header& header, const std::size_t slot); // binding || "slot" || i
_hot _nodiscard std::vector<std::uint8_t> regionAad(const xnote::storage::sealed::Header& header, const std::size_t region); // binding || "region" || i
/* body */
_hot _nodiscard std::uint64_t padme(const std::uint64_t size); // Padme size of size, PADDING_MIN at least
_hot _nodiscard inline std::uint64_t regionOffset(const xnote::storage::sealed::Header& header, const std::size_t region) {return header.size + (region == 1 ? header.regionSizes[0] : 0);};
_hot _nodiscard inline std::size_t slotOffset(const xnote::storage::sealed::Header& header, const std::size_t slot)       {return header.size - xnote::storage::sealed::CHECK_SIZE - 2 * 8 - (xnote::storage::sealed::SLOT_COUNT - slot) * xnote::storage::sealed::SLOT_SIZE;}; // in place overwrite of a slot (wipe, destroy)

} // namespace end

#endif /* FORMAT_H */
