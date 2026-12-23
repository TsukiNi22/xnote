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
    #include "../../crypto/CryptoType.hpp"   // xnote::crypto::ByteSink, CHUNK_SIZE
    #include "../../crypto/Envelope.hpp"     // xnote::crypto::envelope::sealedSize
    #include "BlobType.hpp"                  // xnote::storage::blobs::ByteRange
    #include <string_view>                   // std::string_view
    #include <filesystem>                    // std::filesystem::path
    #include <algorithm>                     // std::max
    #include <cstdint>                       // std::uint64_t
    #include <string>                        // std::string

namespace xnote::storage::blobs { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// The file of a blob, <base folder>/blobs/<id>. Open base: the plain bytes. Sealed base: crypto::envelope of the plain bytes
// (stream id, then records of 1 MiB; the last one 0 to 1 MiB, an empty blob is one empty record), under the blob key; a padded blob
// (level 3) holds padme(size) bytes in the envelope, the bytes after the data being zeros that no range ever reaches.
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
        _cold _nodiscard static std::uint64_t padme(const std::uint64_t size); // Padme size (PURBs, 2019): size rounded up to keep its 2 + log2(log2(size)) leading bits, 12 % more at most; 0 and 1 stay
        /* read */
        _hot static void read(const std::filesystem::path& file, const std::string_view id, const std::uint64_t plain_size, const bool padded, const xnote::crypto::SecureBuffer* key, const xnote::storage::blobs::ByteRange range, const xnote::crypto::ByteSink& sink); // key = the blob key of a sealed base, nullptr for an Open one; the sink gets the bytes of the range in order, from a SecureBuffer span when sealed; StorageBlobRange (outside the size), StorageBlobNotFound (no file), StorageBlobDamaged (file size, a tag), CryptoAuthFailed is turned into StorageBlobDamaged
        _cold _nodiscard static bool owns(const std::filesystem::path& file, const std::string_view id, const xnote::crypto::SecureBuffer& key) noexcept; // the first record of the file opens under this key for this id (the sweep of a sealed base: a file of the other region of a duress base does not)
        /* erase */
        _cold static bool erase(const std::filesystem::path& file, const bool overwrite) noexcept; // overwrite = one pass of random bytes, flushed, then unlink; false when the file is still there

        // ------------ Function ---------- //
        _cold _nodiscard static inline std::uint64_t storedSize(const std::uint64_t plain_size, const bool padded)                  {return padded ? xnote::storage::blobs::BlobFile::padme(plain_size) : plain_size;}; // bytes inside the envelope: plain_size, or padme(plain_size) (zero bytes after the data)
        _cold _nodiscard static inline std::uint64_t fileSize(const std::uint64_t plain_size, const bool sealed, const bool padded) {return sealed ? xnote::crypto::envelope::sealedSize(xnote::storage::blobs::BlobFile::storedSize(plain_size, padded)) : plain_size;}; // bytes of the file: sealedSize(storedSize), or plain_size on an Open base
        _cold _nodiscard static inline std::uint64_t recordCount(const std::uint64_t stored_size)                                   {return std::max<std::uint64_t>(1, (stored_size + xnote::crypto::CHUNK_SIZE - 1) / xnote::crypto::CHUNK_SIZE);}; // max(1, ceil(stored_size / CHUNK_SIZE))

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
