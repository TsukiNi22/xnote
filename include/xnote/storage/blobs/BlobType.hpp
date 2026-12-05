/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file BlobType.hpp

File Description:
##  Blob constants, types and the blob key labels (format: ARCHITECTURE section 4 Blobs)
\**************************************************************/

#ifndef BLOBTYPE_H
    #define BLOBTYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <functional> // std::function
    #include <cstdint>    // std::uint8_t, std::uint64_t
    #include <cstddef>    // std::size_t
    #include <string>     // std::string
    #include <span>       // std::span

namespace xnote::storage::blobs { // namespace start
//----------------------------------------------------------------//
/* DEFINE */

/* limits */
inline constexpr std::uint64_t MAX_BLOB = 4ULL << 30; // bytes of one blob (4 GiB): StorageBlobTooLarge above
inline constexpr std::size_t SNIFF_SIZE = 4096; // first bytes kept to sniff the type
inline constexpr std::size_t MAX_UPLOADS = 2; // uploads at once per base: StorageBlobBusy above
inline constexpr std::size_t ID_SIZE = 32; // characters of an id: 16 random bytes in lower case hex
inline constexpr std::size_t HASH_SIZE = 32; // bytes of the dedup hash (SHA-256 or HMAC-SHA-256)
inline constexpr std::uint64_t ORPHAN_GRACE_SECONDS = 24 * 60 * 60; // a file without a row is swept only after this age

/* names (folder and files, relative to the base folder) */
inline constexpr const char* FOLDER = "blobs"; // <base folder>/blobs/<id>
inline constexpr const char* PART_SUFFIX = ".part"; // an upload in progress: <id>.part, renamed to <id> when complete

/* keys and associated data of a sealed base (all ASCII, no terminator) */
inline constexpr const char* LABEL_ROOT = "xnote/blob"; // blob root key = hkdf(region data key, {}, LABEL_ROOT)
inline constexpr const char* LABEL_BLOB = "xnote/blob/"; // blob key = hkdf(blob root key, {}, LABEL_BLOB + id)
inline constexpr const char* LABEL_DEDUP = "xnote/blob/dedup"; // dedup key = hkdf(region data key, {}, LABEL_DEDUP)
inline constexpr const char* AAD_BLOB = "xnote/blob/v1"; // AAD of the caller: AAD_BLOB || id (then the envelope adds stream id, index, last)

//----------------------------------------------------------------//
/* ENUM */

enum class BlobType: std::uint8_t {
    Image, // png, jpeg, webp, avif
    Gif, // image/gif (animated or not)
    Video, // mp4, webm, ogg, quicktime
    Audio, // mp3, ogg, flac, wav, m4a, opus
    Pdf, // application/pdf
    Model, // glTF (json or glb), OBJ, STL
};

//----------------------------------------------------------------//
/* STRUCT */

// One row of the blobs table
struct Blob {
    std::string id; // ID_SIZE hex characters
    std::uint64_t size = 0; // plain bytes
    std::string mime; // the sniffed type, always one of the accepted list
    xnote::storage::blobs::BlobType type = xnote::storage::blobs::BlobType::Image;
    std::int64_t created = 0; // unix ms
};

// Bytes first..last of a blob, both included (RFC 9110 range, already resolved against the size)
struct ByteRange {
    std::uint64_t first = 0;
    std::uint64_t last = 0;
};

// What an upload gives once its last byte was written: the file is complete as <id>.part, not published yet
struct Draft {
    xnote::storage::blobs::Blob blob;
    std::string hash; // HASH_SIZE raw bytes: SHA-256 (Open base) or HMAC-SHA-256 under the dedup key (sealed)
};

// What a sweep removed: rows of the base only, never a number taken from the folder (decoy rule, ARCHITECTURE "Blobs")
struct SweepResult {
    std::size_t blobs = 0; // rows removed
    std::uint64_t bytes = 0; // their plain sizes
};

// GET /b/{b}/blobs/usage: the rows of the open region only
struct Usage {
    std::size_t count = 0;
    std::uint64_t bytes = 0; // sum of the sizes of the rows
    bool duress = false; // the real region of a base with a duress passphrase (meta `duress` is decoy or wipe); always false for the decoy
};

//----------------------------------------------------------------//
/* TYPEDEF */

using ByteConsumer = std::function<void(const std::span<const std::uint8_t> bytes)>; // takes a piece of the body (throws to stop the read)
using BodyPump = std::function<void(const xnote::storage::blobs::ByteConsumer& consumer)>; // reads the request body piece by piece into the consumer (the server: ContentReader)

} // namespace end
#endif /* BLOBTYPE_H */
