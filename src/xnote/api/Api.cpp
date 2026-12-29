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
##  @file Api.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/api/IWorkerAccess.hpp"
#include "xnote/api/IRecordStore.hpp"
#include "xnote/api/wire/Errors.hpp"
#include "xnote/server/Router.hpp"
#include "xnote/api/wire/Json.hpp"
#include "xnote/api/wire/Wire.hpp"
#include "xnote/search/Index.hpp"
#include "xnote/api/Api.hpp"
#include <shared_mutex>
#include <string_view>
#include <functional>
#include <utility>
#include <chrono>
#include <future>
#include <string>
#include <mutex>

namespace {

constexpr std::chrono::seconds SAVE_WAIT(20); // longest wait for the file of a sealed base before a write is answered with an error

}

/* ------------------------------- setup ------------------------------- */

xnote::server::Handler xnote::api::Api::blob_(xnote::server::Response (xnote::api::Blobs::*route)(const xnote::server::Request&) const) const
{
    return [this, route](const xnote::server::Request& request) {
        try {
            return ((*this->_blobs).*route)(request);
        } catch (...) {
            return xnote::api::Errors::fromCurrent();
        }
    };
}

void xnote::api::Api::install(xnote::server::Router& router)
{
    const std::string base = "/api/v1";

    router.setAround([this](const xnote::server::Request& request, const xnote::server::Handler& handler) {
        return this->durable_(request, handler);
    });
    router.add(xnote::server::Method::Get, base + "/session", this->guard_(&xnote::api::Api::getSession_));
    router.add(xnote::server::Method::Get, base + "/bases", this->guard_(&xnote::api::Api::getBases_));
    router.add(xnote::server::Method::Post, base + "/bases", this->guard_(&xnote::api::Api::createBase_));
    router.add(xnote::server::Method::Post, base + "/bases/{b}/unlock", this->guard_(&xnote::api::Api::unlockBase_));
    router.add(xnote::server::Method::Post, base + "/bases/{b}/open", this->guard_(&xnote::api::Api::openBase_));
    router.add(xnote::server::Method::Post, base + "/bases/{b}/lock", this->guard_(&xnote::api::Api::lockBase_));
    router.add(xnote::server::Method::Get, base + "/install", this->guard_(&xnote::api::Api::getInstall_));
    router.add(xnote::server::Method::Get, base + "/install/targets", this->guard_(&xnote::api::Api::getTargets_));
    router.add(xnote::server::Method::Post, base + "/install/check", this->guard_(&xnote::api::Api::checkInstall_));
    router.add(xnote::server::Method::Post, base + "/install", this->guard_(&xnote::api::Api::runInstall_));
    router.add(xnote::server::Method::Get, base + "/jobs/{j}", this->guard_(&xnote::api::Api::getJob_));
    router.add(xnote::server::Method::Post, base + "/jobs/{j}/launch", this->guard_(&xnote::api::Api::launchJob_));
    router.add(xnote::server::Method::Post, base + "/bases/scan", this->guard_(&xnote::api::Api::scanBases_));
    router.add(xnote::server::Method::Get, base + "/bases/{b}/settings", this->guard_(&xnote::api::Api::getSettings_));
    router.add(xnote::server::Method::Put, base + "/bases/{b}/settings", this->guard_(&xnote::api::Api::putSettings_));
    this->_blobs = std::make_unique<xnote::api::Blobs>([this](const xnote::server::Request& request, const bool write) -> xnote::storage::blobs::BlobService& {
        const xnote::api::Api::Entry entry = this->resolve_(request, write);

        if (entry.blobs == nullptr) throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerNotFound, "no blobs in this base");
        return *entry.blobs;
    }, [this](const xnote::server::Request& request) {
        std::shared_lock<std::shared_mutex> lock(this->_lock);
        const auto it = this->_bases.find(request.params.at("b"));

        return it == this->_bases.end() || it->second.info.level > 0; // encrypted or sensitive: no-store, no ETag
    });
    router.add(xnote::server::Method::Post, base + "/b/{b}/blobs", this->blob_(&xnote::api::Blobs::upload));
    router.add(xnote::server::Method::Get, base + "/b/{b}/blobs/usage", this->blob_(&xnote::api::Blobs::usage));
    router.add(xnote::server::Method::Get, base + "/b/{b}/blobs/{id}", this->blob_(&xnote::api::Blobs::download));
    router.add(xnote::server::Method::Get, base + "/b/{b}/blobs/{id}/info", this->blob_(&xnote::api::Blobs::info));
    router.add(xnote::server::Method::Delete, base + "/b/{b}/blobs/{id}", this->blob_(&xnote::api::Blobs::remove));
    router.add(xnote::server::Method::Get, base + "/b/{b}/{kind}", this->guard_(&xnote::api::Api::listRecords_));
    router.add(xnote::server::Method::Post, base + "/b/{b}/{kind}", this->guard_(&xnote::api::Api::createRecord_));
    router.add(xnote::server::Method::Get, base + "/b/{b}/{kind}/{id}", this->guard_(&xnote::api::Api::getRecord_));
    router.add(xnote::server::Method::Put, base + "/b/{b}/{kind}/{id}", this->guard_(&xnote::api::Api::replaceRecord_));
    router.add(xnote::server::Method::Patch, base + "/b/{b}/{kind}/{id}", this->guard_(&xnote::api::Api::patchRecord_));
    router.add(xnote::server::Method::Delete, base + "/b/{b}/{kind}/{id}", this->guard_(&xnote::api::Api::deleteRecord_));
    router.add(xnote::server::Method::Get, base + "/b/{b}/calendar", this->guard_(&xnote::api::Api::getCalendar_));
    router.add(xnote::server::Method::Get, base + "/b/{b}/tasks", this->guard_(&xnote::api::Api::getTasks_));
    router.add(xnote::server::Method::Get, base + "/b/{b}/journal", this->guard_(&xnote::api::Api::getJournal_));
    router.add(xnote::server::Method::Post, base + "/b/{b}/templates/{id}/use", this->guard_(&xnote::api::Api::useTemplate_));
    router.add(xnote::server::Method::Get, base + "/b/{b}/{kind}/{id}/backlinks", this->guard_(&xnote::api::Api::getBacklinks_));
    router.add(xnote::server::Method::Get, base + "/b/{b}/settings/content", this->guard_(&xnote::api::Api::getContent_));
    router.add(xnote::server::Method::Put, base + "/b/{b}/settings/content", this->guard_(&xnote::api::Api::putContent_));
}

void xnote::api::Api::setPublisher(xnote::api::Publisher publisher)
{
    std::unique_lock<std::shared_mutex> lock(this->_lock);

    this->_publisher = std::move(publisher);
}

void xnote::api::Api::setObserver(xnote::api::BaseObserver observer)
{
    std::unique_lock<std::shared_mutex> lock(this->_lock);

    this->_observer = std::move(observer);
}

void xnote::api::Api::notify_(const std::string& id, const bool opened) const
{
    xnote::api::BaseObserver observer;

    {
        std::shared_lock<std::shared_mutex> lock(this->_lock);

        observer = this->_observer;
    }
    if (!observer) return;
    try {
        observer(id, opened);
    } catch (...) { // the guard never stops a request
        return;
    }
}

void xnote::api::Api::addBlobs(const std::string& id, xnote::storage::blobs::BlobService& blobs)
{
    std::unique_lock<std::shared_mutex> lock(this->_lock);
    const auto it = this->_bases.find(id);

    if (it != this->_bases.end()) it->second.blobs = &blobs;
}

void xnote::api::Api::register_(const xnote::api::BaseInfo& info, xnote::api::IRecordStore& store, xnote::storage::blobs::BlobService* blobs) const
{
    const std::string id = info.id;

    {
        std::unique_lock<std::shared_mutex> lock(this->_lock);

        this->_bases[id] = {info, &store, blobs};
    }
    const xnote::api::IWorkerAccess* access = dynamic_cast<const xnote::api::IWorkerAccess*>(&store);
    xnote::storage::BaseWorker* worker = access != nullptr ? &access->getWorker() : nullptr; // it outlives its own listener calls
    std::shared_ptr<xnote::api::Api::Alive> alive = this->_alive;

    store.setListener([this, id, worker, alive](const xnote::storage::Change& change) { // the worker thread of the base
        std::shared_lock<std::shared_mutex> guard(alive->lock); // the Api waits for this call before it ends
        xnote::api::Publisher publisher;

        if (!alive->alive) return;
        if (worker != nullptr) { // the search index: its queue goes into FTS5 after each write (the triggers cannot write FTS5)
            try {
                (void)xnote::search::Index::flush(worker->getBase().getHandle());
            } catch (...) { /* the next search flushes it again */ }
        }

        {
            std::shared_lock<std::shared_mutex> lock(this->_lock);

            publisher = this->_publisher;
        }
        if (publisher) publisher("change", xnote::api::Wire::change(id, change));
    });
}

void xnote::api::Api::removeBase(const std::string& id)
{
    std::unique_lock<std::shared_mutex> lock(this->_lock);

    this->_bases.erase(id);
}

std::uint64_t xnote::api::Api::sweepBlobs(const std::string& id) const
{
    std::shared_lock<std::shared_mutex> lock(this->_lock);
    const auto it = this->_bases.find(id);

    if (it == this->_bases.end() || it->second.blobs == nullptr || it->second.info.locked) return 0;
    return it->second.blobs->sweep().blobs;
}

xnote::storage::blobs::BlobService* xnote::api::Api::blobsOf(const std::string& id) const
{
    std::shared_lock<std::shared_mutex> lock(this->_lock);
    const auto it = this->_bases.find(id);

    if (it == this->_bases.end() || it->second.info.locked) return nullptr;
    return it->second.blobs;
}

bool xnote::api::Api::find(const std::string& id, xnote::api::BaseInfo& info, xnote::api::IRecordStore*& store) const
{
    std::shared_lock<std::shared_mutex> lock(this->_lock);
    const auto it = this->_bases.find(id);

    if (it == this->_bases.end() || it->second.store == nullptr || it->second.info.locked) return false;
    info = it->second.info;
    store = it->second.store;
    return true;
}

/* ------------------------------- tools ------------------------------- */

xnote::api::Api::Entry xnote::api::Api::resolve_(const xnote::server::Request& request, const bool write) const
{
    std::shared_lock<std::shared_mutex> lock(this->_lock);
    const auto it = this->_bases.find(request.params.at("b"));

    if (it == this->_bases.end()) {
        if (this->_catalog != nullptr) { // a base of the install that was never unlocked: locked, not unknown
            (void)this->_catalog->find(request.params.at("b")); // ApiBaseNotFound, InstallBaseDestroyed
            throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBaseLocked);
        }
        throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBaseNotFound);
    }
    if (it->second.info.locked || it->second.store == nullptr) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBaseLocked);
    if (write && it->second.info.readOnly) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageReadOnly);
    return it->second;
}

xnote::server::Handler xnote::api::Api::guard_(xnote::server::Response (xnote::api::Api::*route)(const xnote::server::Request&) const)
{
    return [this, route](const xnote::server::Request& request) {
        try {
            return (this->*route)(request);
        } catch (...) {
            return xnote::api::Errors::fromCurrent();
        }
    };
}

void xnote::api::Api::flush_(const std::string& id, const bool only_after_failure) const
{
    std::future<void> saved;

    {
        std::shared_lock<std::shared_mutex> lock(this->_lock); // the worker lives while its base is registered
        const auto it = this->_bases.find(id);
        const xnote::api::IWorkerAccess* access = nullptr;

        if (it == this->_bases.end() || it->second.store == nullptr) return;
        access = dynamic_cast<const xnote::api::IWorkerAccess*>(it->second.store);
        if (access == nullptr || (only_after_failure && !access->getWorker().isSaveFailed())) return;
        saved = access->getWorker().flush();
    }
    if (saved.wait_for(SAVE_WAIT) != std::future_status::ready) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "the base is not written to disk yet");
    saved.get();
}

xnote::server::Response xnote::api::Api::durable_(const xnote::server::Request& request, const xnote::server::Handler& handler) const
{
    const auto id = request.params.find("b");

    if (request.method == xnote::server::Method::Get || id == request.params.end() || !request.path.starts_with("/api/v1/b/")) return handler(request);
    try {
        xnote::server::Response response;

        this->flush_(id->second, true); // a resent change must not be found "already there" while nothing is on disk
        response = handler(request);
        if (response.status < 300 && response.status != 202) this->flush_(id->second, false); // 202: a job only accepted (it may wait long), its state tells its end
        return response;
    } catch (...) {
        return xnote::api::Errors::fromCurrent();
    }
}

/* ------------------------------- routes ------------------------------- */

xnote::server::Response xnote::api::Api::getSession_(_unused const xnote::server::Request& request) const
{
    xnote::server::Response response;

    response.body = xnote::api::Json::data(xnote::api::Wire::session(this->_session), 0);
    return response;
}
