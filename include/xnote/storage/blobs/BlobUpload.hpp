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
##  @file BlobUpload.hpp

File Description:
##  One upload in progress: bytes in, a complete <id>.part out (sealed: ciphertext only)
\**************************************************************/

#ifndef BLOBUPLOAD_H
    #define BLOBUPLOAD_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                 // _hot, _cold, _nodiscard
    #include "../../crypto/EnvelopeWriter.hpp" // xnote::crypto::EnvelopeWriter
    #include "../../crypto/SecureBuffer.hpp"   // xnote::crypto::SecureBuffer
    #include "../sealed/File.hpp"              // xnote::storage::sealed::File
    #include "BlobType.hpp"                    // xnote::storage::blobs::Draft
    #include "Digest.hpp"                      // xnote::storage::blobs::Digest
    #include <string_view>                     // std::string_view
    #include <filesystem>                      // std::filesystem::path
    #include <cstdint>                         // std::uint8_t, std::uint64_t
    #include <fstream>                         // std::ofstream
    #include <memory>                          // std::unique_ptr
    #include <string>                          // std::string
    #include <vector>                          // std::vector
    #include <span>                            // std::span

namespace xnote::storage::blobs { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Written by the thread of the request, never the whole file in RAM: the first SNIFF_SIZE bytes are held to sniff the type
// (then sent on), each piece goes to the digest and, sealed, to the EnvelopeWriter (one 1 MiB chunk of plain text at most, in
// a SecureBuffer) whose records are written to <id>.part (0600; Windows: no sharing). A sealed base never writes a plain byte
// to disk, a temporary file included. Not thread safe: one request owns it
class BlobUpload {
    private:
        std::filesystem::path _part; // <folder>/blobs/<id>.part
        std::string _id;
        std::string _declared; // Content-Type of the request, without parameters
        std::uint64_t _expected = 0; // Content-Length
        std::uint64_t _written = 0;
        bool _sealed = false;
        bool _padded = false; // Padme zeros after the data (level 3)
        bool _started = false; // type known, part file open
        bool _done = false;
        xnote::crypto::SecureBuffer _head; // first SNIFF_SIZE bytes until the type is known
        std::string _mime; // the sniffed type, once known
        xnote::storage::blobs::BlobType _type = xnote::storage::blobs::BlobType::Image;
        std::unique_ptr<xnote::storage::sealed::File> _file; // the part file
        xnote::crypto::SecureBuffer _key; // blob key of a sealed base (the writer holds its own copy)
        std::unique_ptr<xnote::crypto::EnvelopeWriter> _writer; // sealed only
        xnote::storage::blobs::Digest _digest;

        // ---------- Pre-Function -------- //
        void start_(void); // sniff the head, open the part file and the writer, send the head on
        void emit_(const std::span<const std::uint8_t> bytes); // digest, then the writer (sealed) or the file

    public:
        // ---------- Pre-Function -------- //
        _hot void write(const std::span<const std::uint8_t> bytes); // StorageBlobMime (first piece or SNIFF_SIZE reached), StorageBlobTooLarge (more than expected or MAX_BLOB), StorageIo, StorageBlobMime
        _hot _nodiscard xnote::storage::blobs::Draft finish(void); // the count must match Content-Length (else StorageBlobDamaged), last record, flush, fsync, close; the file stays <id>.part
        _cold void abort(void) noexcept; // close and remove the part file (also done by the destructor of an unfinished upload)

        // ------------ Operator ---------- //
        BlobUpload& operator=(const BlobUpload& other) = delete;
        BlobUpload& operator=(BlobUpload&& other) = delete;

        // ---------- Constructor --------- //
        BlobUpload(const std::filesystem::path& folder, const std::string_view id, const std::string_view declared, const std::uint64_t expected, const xnote::crypto::SecureBuffer* key, const xnote::crypto::SecureBuffer* dedup_key, const bool padded); // id = the new blob id (BlobFile::newId), key = blob key of that id of a sealed base (nullptr: Open), dedup_key = the HMAC key (nullptr: plain SHA-256); StorageBlobTooLarge when expected is over MAX_BLOB, StorageNoSpace when the free space is under it, StorageIo
        BlobUpload(const BlobUpload& other) = delete;
        BlobUpload(BlobUpload&& other) = delete;

        // ----------- Destructor --------- //
        ~BlobUpload() noexcept; // abort when not finished
};

} // namespace end
#endif /* BLOBUPLOAD_H */
