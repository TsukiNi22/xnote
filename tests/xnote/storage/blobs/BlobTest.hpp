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
##  @file BlobTest.hpp

File Description:
##  Fixture of the blob tests: a base of a given level with its blob store and service
\**************************************************************/

#ifndef BLOBTEST_H
    #define BLOBTEST_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>                           // IException, ExternalCode
    #include "xnote/storage/sealed/SealedTest.hpp"       // tests::sealed::secret, spec, pattern
    #include "xnote/storage/blobs/BlobService.hpp"       // xnote::storage::blobs::BlobService, BlobStore
    #include "xnote/storage/blobs/BlobFile.hpp"          // xnote::storage::blobs::BlobFile
    #include "xnote/storage/BaseWorker.hpp"              // xnote::storage::BaseWorker
    #include "xnote/storage/TempBase.hpp"                // tests::storage::TempBase
    #include <algorithm>                                 // std::min
    #include <cstdint>                                   // std::uint8_t
    #include <memory>                                    // std::unique_ptr
    #include <string>                                    // std::string
    #include <vector>                                    // std::vector
    #include <span>                                      // std::span

namespace tests::blobs { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// The bytes of a PNG start (8 bytes of magic number) then a pattern: a file the sniffer accepts, size bytes long (8 at least)
inline std::vector<std::uint8_t> png(const std::size_t size, const std::uint8_t seed = 1)
{
    std::vector<std::uint8_t> out = tests::sealed::pattern(size, seed);
    const std::uint8_t magic[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};

    std::copy(magic, magic + 8, out.begin());
    return out;
}

// The body of a request: pieces of 70 000 bytes
inline xnote::storage::blobs::BodyPump pump(const std::vector<std::uint8_t>& bytes, const std::size_t piece = 70000)
{
    return [&bytes, piece](const xnote::storage::blobs::ByteConsumer& consume) {
        for (std::size_t at = 0; at < bytes.size(); at += piece)
            consume(std::span<const std::uint8_t>(bytes.data() + at, std::min(piece, bytes.size() - at)));
    };
}

//----------------------------------------------------------------//
/* CLASS */

// One base of the kind asked, its blob store and service. level 0: Open; 1: sealed, not sensitive (no padding); 3: sealed, restricted (padded)
class Rig {
    public:
        tests::storage::TempBase temp;
        std::unique_ptr<xnote::storage::BaseWorker> worker;
        std::unique_ptr<xnote::storage::blobs::BlobStore> store;
        std::unique_ptr<xnote::storage::blobs::BlobService> service;
        int level = 0;

        void start(const bool read_only = false)
        {
            const std::filesystem::path folder = this->temp.getFolder();

            if (this->level == 0) {
                this->worker = std::make_unique<xnote::storage::BaseWorker>(folder, read_only);
                this->store = std::make_unique<xnote::storage::blobs::BlobStore>(folder, false);
            } else {
                xnote::storage::sealed::UnlockResult result;
                xnote::storage::sealed::CreateSpec spec = tests::sealed::spec();

                spec.level = this->level;
                this->worker = xnote::storage::BaseWorker::createSealed(folder, spec, tests::sealed::secret(tests::sealed::REAL), nullptr);
                this->keys();
            }
            this->service = std::make_unique<xnote::storage::blobs::BlobService>(*this->worker, *this->store);
        }

        void keys(void)
        {
            std::pair<xnote::crypto::SecureBuffer, xnote::crypto::SecureBuffer> pair = this->worker->submitBase([](xnote::storage::Base& base) {
                return std::make_pair(base.subKey(xnote::storage::blobs::LABEL_ROOT), base.subKey(xnote::storage::blobs::LABEL_DEDUP));
            }).get();

            this->store = std::make_unique<xnote::storage::blobs::BlobStore>(this->temp.getFolder(), std::move(pair.first), std::move(pair.second), (this->level & 2) != 0);
        }

        // upload, then the bytes of range back
        xnote::storage::blobs::UploadResult upload(const std::vector<std::uint8_t>& bytes, const std::string& type = "image/png") {return this->service->upload(type, bytes.size(), tests::blobs::pump(bytes));};

        std::vector<std::uint8_t> read(const xnote::storage::blobs::Blob& blob, const std::uint64_t first, const std::uint64_t last) const
        {
            std::vector<std::uint8_t> out;

            this->service->read(blob, {first, last}, [&out](const std::span<const std::uint8_t> bytes) {out.insert(out.end(), bytes.begin(), bytes.end());});
            return out;
        }

        std::filesystem::path file(const std::string& id) const {return xnote::storage::blobs::BlobFile::path(this->temp.getFolder(), id);};

        explicit Rig(const int level_of_base): temp(level_of_base == 0 ? false : true), level{level_of_base}
        {
            /* Nothing */
        }
};

} // namespace end
#endif /* BLOBTEST_H */
