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
##  @file BlobService.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobService.hpp"
#include "xnote/storage/blobs/BlobTable.hpp"
#include "xnote/storage/blobs/BlobFile.hpp"
#include "xnote/storage/Sql.hpp"
#include <string_view>
#include <exception>
#include <optional>
#include <cstdint>
#include <cstddef>
#include <future>
#include <string>
#include <vector>
#include <span>
#include <set>

namespace {

using utils::exception::ExternalCode;

template<typename R>
R wait(std::future<R> result, const std::chrono::seconds timeout)
{
    if (result.wait_for(timeout) != std::future_status::ready) _unlikely
        throw utils::exception::ErrorException(ExternalCode::ApiTimeout, "no answer of the base worker");
    return result.get();
}

}

xnote::storage::blobs::UploadResult xnote::storage::blobs::BlobService::upload(const std::string_view declared, const std::uint64_t length, const xnote::storage::blobs::BodyPump& pump)
{
    xnote::storage::blobs::UploadResult out;
    xnote::storage::blobs::Draft draft;
    std::shared_ptr<xnote::storage::blobs::BlobUpload> upload;

    if (this->_worker.getBase().isReadOnly()) _unlikely
        throw utils::exception::ErrorException(ExternalCode::StorageReadOnly, "the base is open read-only");
    upload = this->_store.begin(declared, length);
    pump([this, &upload](const std::span<const std::uint8_t> bytes) {
        if (this->_store.isClosed()) _unlikely
            throw utils::exception::ErrorException(ExternalCode::StorageBaseClosed, "the base is closed");
        upload->write(bytes);
    });
    draft = upload->finish();
    out = wait(this->_worker.submitBase([draft](xnote::storage::Base& base) {
        xnote::storage::blobs::BlobTable table(base);
        const std::optional<xnote::storage::blobs::Blob> same = table.findByHash(draft.hash);

        if (same.has_value()) return xnote::storage::blobs::UploadResult{*same, true};
        table.insert(draft, draft.blob.created);
        return xnote::storage::blobs::UploadResult{draft.blob, false};
    }), this->_timeout);
    if (out.reused) {
        this->_store.discard(draft);
        return out;
    }
    try {
        this->_store.publish(draft);
    } catch (...) {
        const std::string id = draft.blob.id;

        (void)wait(this->_worker.submitBase([id](xnote::storage::Base& base) {return xnote::storage::blobs::BlobTable(base).remove(id);}), this->_timeout);
        this->_store.discard(draft);
        throw;
    }
    return out;
}

xnote::storage::blobs::Blob xnote::storage::blobs::BlobService::info(const std::string_view id) const
{
    const std::string key(id);
    std::optional<xnote::storage::blobs::Blob> found;

    if (!xnote::storage::blobs::BlobFile::isId(id)) _unlikely
        throw utils::exception::ErrorException(ExternalCode::StorageBlobNotFound, "no such blob");
    found = wait(this->_worker.submitBase([key](xnote::storage::Base& base) {return xnote::storage::blobs::BlobTable(base).find(key);}), this->_timeout);
    if (!found.has_value()) _unlikely
        throw utils::exception::ErrorException(ExternalCode::StorageBlobNotFound, "no such blob");
    return *found;
}

void xnote::storage::blobs::BlobService::read(const xnote::storage::blobs::Blob& blob, const xnote::storage::blobs::ByteRange range, const xnote::crypto::ByteSink& sink) const
{
    this->_store.read(blob, range, sink);
}

void xnote::storage::blobs::BlobService::remove(const std::string_view id)
{
    const std::string key(id);

    if (this->_worker.getBase().isReadOnly()) _unlikely
        throw utils::exception::ErrorException(ExternalCode::StorageReadOnly, "the base is open read-only");
    if (!xnote::storage::blobs::BlobFile::isId(id)) _unlikely
        throw utils::exception::ErrorException(ExternalCode::StorageBlobNotFound, "no such blob");
    wait(this->_worker.submitBase([key](xnote::storage::Base& base) {
        xnote::storage::blobs::BlobTable table(base);

        if (!table.find(key).has_value()) throw utils::exception::ErrorException(ExternalCode::StorageBlobNotFound, "no such blob");
        const std::optional<xnote::storage::Ref> user = table.liveUser(key);

        if (user.has_value()) throw utils::exception::ErrorException(ExternalCode::StorageBlobInUse, user->kind + " " + user->id);
        (void)table.remove(key);
    }), this->_timeout);
    (void)this->_store.erase(key);
}

xnote::storage::blobs::SweepResult xnote::storage::blobs::BlobService::sweep(void)
{
    struct Outcome {
        std::vector<xnote::storage::blobs::Blob> removed;
        std::set<std::string> known;
    };
    xnote::storage::blobs::SweepResult out;
    Outcome outcome;

    if (this->_worker.getBase().isReadOnly()) return out;
    outcome = wait(this->_worker.submitBase([](xnote::storage::Base& base) {
        xnote::storage::blobs::BlobTable table(base);
        Outcome result;

        result.removed = table.unused(xnote::storage::sql::now() - static_cast<std::int64_t>(xnote::storage::blobs::ORPHAN_GRACE_SECONDS) * 1000);
        for (const xnote::storage::blobs::Blob& blob: result.removed) (void)table.remove(blob.id);
        result.known = table.ids();
        return result;
    }), this->_timeout);
    for (const xnote::storage::blobs::Blob& blob: outcome.removed) {
        (void)this->_store.erase(blob.id);
        ++out.blobs;
        out.bytes += blob.size;
    }
    this->_store.sweep(outcome.known);
    return out;
}

xnote::storage::blobs::Usage xnote::storage::blobs::BlobService::usage(void) const
{
    return wait(this->_worker.submitBase([](xnote::storage::Base& base) {return xnote::storage::blobs::BlobTable(base).usage();}), this->_timeout);
}
