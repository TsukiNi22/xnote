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
##  @file BlobFile.hpp

File Description:
##  One blob file: sizes, random access read by record, erase
\**************************************************************/

#ifndef BLOBFILE_H
    #define BLOBFILE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _hot, _cold, _nodiscard
    #include "../../crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include "../../crypto/CryptoType.hpp"   // xnote::crypto::ByteSink
    #include "BlobType.hpp"                  // xnote::storage::blobs::ByteRange
    #include <string_view>                   // std::string_view
    #include <filesystem>                    // std::filesystem::path
    #include <cstdint>                       // std::uint64_t
    #include <string>                        // std::string

namespace xnote::storage::blobs { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// The file of a blob, <base folder>/blobs/<id>. Open base: the plain bytes. Sealed base: crypto::envelope of the plain bytes
// (stream id, then records of 1 MiB; the last one 0 to 1 MiB, an empty blob is one empty record), under the blob key.
// Record i sits at 16 + i * RECORD_SIZE and its AAD is AAD_BLOB || id || stream id || i (u64 big endian) || last (1 byte), the
// layout of Envelope.hpp: a range is opened record by record with crypto::aead::decrypt, never the whole file
class BlobFile {
    public:
        // ---------- Pre-Function -------- //
        /* names */
        _cold _nodiscard static bool isId(const std::string_view id); // ID_SIZE characters of [0-9a-f]
        _cold _nodiscard static std::string newId(void); // 16 random bytes in hex
        _cold _nodiscard static std::filesystem::path path(const std::filesystem::path& folder, const std::string_view id); // <folder>/blobs/<id> (StorageInvalidId when the id is not valid: no path is built from an outside string)
        /* sizes */
        _cold _nodiscard static std::uint64_t fileSize(const std::uint64_t plain_size, const bool sealed); // bytes of the file of plain_size bytes
        _cold _nodiscard static std::uint64_t recordCount(const std::uint64_t plain_size); // max(1, ceil(plain_size / CHUNK_SIZE))
        /* read */
        _hot void read(const std::filesystem::path& file, const std::string_view id, const std::uint64_t plain_size, const xnote::crypto::SecureBuffer* key, const xnote::storage::blobs::ByteRange range, const xnote::crypto::ByteSink& sink); // key = the blob key of a sealed base, nullptr for an Open one; the sink gets the bytes of the range in order, from a SecureBuffer span when sealed; StorageBlobRange (outside the size), StorageBlobDamaged (file size, a tag, a missing file), CryptoAuthFailed is turned into StorageBlobDamaged
        /* erase */
        _cold static bool erase(const std::filesystem::path& file, const bool overwrite) noexcept; // overwrite = one pass of random bytes, flushed, then unlink; false when the file is still there

        // ------------ Operator ---------- //
        BlobFile& operator=(const BlobFile& other) = delete;
        BlobFile& operator=(BlobFile&& other) = delete;

        // ---------- Constructor --------- //
        BlobFile() = delete;
        BlobFile(const BlobFile& other) = delete;
        BlobFile(BlobFile&& other) = delete;

        // ----------- Destructor --------- //
        ~BlobFile() = default;
};

} // namespace end
#endif /* BLOBFILE_H */
