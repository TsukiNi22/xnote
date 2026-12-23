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
##  @file BaseOpener.cpp

File Description:
##  Open and sealed bases for the picker: probe, create, unlock, open, lock and wipe over the storage workers
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/RepositoryRecords.hpp"
#include "xnote/storage/sealed/SealedType.hpp"
#include "xnote/install/InstallType.hpp"
#include "xnote/notebook/Notebook.hpp"
#include "xnote/notebook/demo/Starter.hpp"
#include "xnote/notebook/tables/Tables.hpp"
#include "xnote/notebook/RepositoryRecords.hpp"
#include "xnote/core/base/BaseOpener.hpp"
#include "xnote/guard/Destruct.hpp"
#include "xnote/storage/blobs/BlobService.hpp"
#include "xnote/storage/blobs/BlobStore.hpp"
#include "xnote/storage/Base.hpp"
#include <system_error>
#include <string_view>
#include <filesystem>
#include <exception>
#include <iostream>
#include <charconv>
#include <optional>
#include <cstdint>
#include <utility>
#include <chrono>
#include <string>
#include <mutex>

#define XNOTE_RETIRED_MAX 64 // closed stores kept for the late requests

using utils::exception::ErrorException;
using utils::exception::ExternalCode;

/* ------------------------------- helpers ------------------------------- */

namespace {

// notebook, profiler, vault (StorageInvalidSpec otherwise)
xnote::storage::Mode mode_of(const std::string& name)
{
    if (name == "notebook") return xnote::storage::Mode::Notebook;
    if (name == "profiler") return xnote::storage::Mode::Profiler;
    if (name == "vault") return xnote::storage::Mode::Vault;
    throw ErrorException(ExternalCode::StorageInvalidSpec, "mode");
}

// The date of a creation time (unix ms as text), ex: 2026-12-04; empty when it is not one
std::string date_of(const std::string& unixMs)
{
    std::int64_t value = 0;
    const std::from_chars_result parsed = std::from_chars(unixMs.data(), unixMs.data() + unixMs.size(), value);

    if (unixMs.empty() || parsed.ec != std::errc() || parsed.ptr != unixMs.data() + unixMs.size()) return {};
    const std::chrono::sys_days day = std::chrono::floor<std::chrono::days>(std::chrono::sys_time<std::chrono::milliseconds>(std::chrono::milliseconds(value)));
    const std::chrono::year_month_day date{day};
    char text[16] = {0};

    (void)std::snprintf(text, sizeof(text), "%04d-%02u-%02u", static_cast<int>(date.year()), static_cast<unsigned>(date.month()), static_cast<unsigned>(date.day()));
    return text;
}

xnote::storage::sealed::DuressAction duress_of(const std::string& action)
{
    if (action.empty()) return xnote::storage::sealed::DuressAction::None;
    if (action == "decoy") return xnote::storage::sealed::DuressAction::Decoy;
    if (action == "wipe") return xnote::storage::sealed::DuressAction::Wipe;
    throw ErrorException(ExternalCode::StorageInvalidSpec, "duress action");
}

} // namespace

/* ------------------------------- tools ------------------------------- */

xnote::install::OpenedBase xnote::core::BaseOpener::adopt_(const std::filesystem::path& folder, std::unique_ptr<xnote::storage::BaseWorker> worker)
{
    xnote::install::OpenedBase opened;
    xnote::core::BaseOpener::Live live;
    const xnote::storage::Base& base = worker->getBase();

    opened.entry.name = base.getName();
    opened.entry.owner = base.getOwner();
    opened.entry.created = date_of(base.getCreated());
    opened.entry.readOnly = base.isReadOnly();
    live.worker = std::move(worker);
    live.store = std::make_unique<xnote::core::BaseStore>(*live.worker);
    opened.store = live.store.get();
    if (base.getKind() == xnote::storage::BaseKind::Sealed) { // the two keys of the blobs come from the data key, on the worker thread that owns it
        std::pair<xnote::crypto::SecureBuffer, xnote::crypto::SecureBuffer> keys = live.worker->submitBase([](xnote::storage::Base& open) {
            const std::string_view root = xnote::storage::blobs::LABEL_ROOT;
            const std::string_view dedup = xnote::storage::blobs::LABEL_DEDUP;

            return std::make_pair(open.subKey(root), open.subKey(dedup));
        }).get();

        live.blobStore = std::make_unique<xnote::storage::blobs::BlobStore>(folder, std::move(keys.first), std::move(keys.second), (base.getLevel() & 2) != 0);
    } else live.blobStore = std::make_unique<xnote::storage::blobs::BlobStore>(folder, base.getLevel() > 0);
    live.blobs = std::make_unique<xnote::storage::blobs::BlobService>(*live.worker, *live.blobStore);
    if (base.getMode() == xnote::storage::Mode::Notebook && !base.isReadOnly()) { // tables of older bases keep their rows inside: split once (idempotent, cheap when there is nothing to do)
        try {
            (void)live.worker->submit([](xnote::storage::Repository& repository) {
                xnote::notebook::RepositoryRecords records(repository);

                return xnote::notebook::tables::Tables(records).split();
            }).get();
        } catch (...) {
            /* the next open tries again */
        }
    }
    opened.blobs = live.blobs.get();
    try {
        (void)live.blobs->sweep(); // orphans of a crash; a read-only open does nothing
    } catch (...) {
        /* the next open tries again */
    }
    std::lock_guard<std::mutex> lock(this->_lock);

    if (!this->_live.emplace(folder.generic_string(), std::move(live)).second) throw ErrorException(ExternalCode::InstallAlreadyUnlocked);
    return opened;
}

bool xnote::core::BaseOpener::retire_(const std::filesystem::path& folder, xnote::core::BaseOpener::Live& taken)
{
    std::lock_guard<std::mutex> lock(this->_lock);
    const auto it = this->_live.find(folder.generic_string());

    if (it == this->_live.end()) return false;
    taken = std::move(it->second);
    this->_live.erase(it);
    return true;
}

void xnote::core::BaseOpener::keep_(xnote::core::BaseOpener::Live live)
{
    std::lock_guard<std::mutex> lock(this->_lock);

    this->_retired.push_back(std::move(live));
    if (this->_retired.size() > XNOTE_RETIRED_MAX) this->_retired.erase(this->_retired.begin());
}

/* ------------------------------- probe, create ------------------------------- */

std::optional<xnote::install::BaseEntry> xnote::core::BaseOpener::probe(const std::filesystem::path& folder) const
{
    const std::optional<xnote::storage::Peek> peek = xnote::storage::Base::peek(folder);
    xnote::install::BaseEntry entry;

    if (!peek) return std::nullopt;
    entry.mode = xnote::storage::Base::modeName(peek->mode);
    entry.level = peek->level;
    if (peek->kind == xnote::storage::BaseKind::Sealed) {
        entry.kind = "sealed";
        entry.alias = peek->alias;
        entry.displayName = peek->displayName;
        entry.maxFailures = peek->maxFailures;
        entry.locked = true;
        return entry;
    }
    entry.kind = "open";
    entry.alias = peek->name.empty() ? folder.filename().string() : peek->name;
    entry.name = peek->name;
    entry.owner = peek->owner;
    entry.created = date_of(peek->created);
    return entry;
}

xnote::install::OpenedBase xnote::core::BaseOpener::create(const std::filesystem::path& folder, const xnote::install::CreateSpec& spec, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress)
{
    const xnote::storage::Mode mode = mode_of(spec.mode);

    std::unique_ptr<xnote::storage::BaseWorker> worker;

    if ((spec.level & XNOTE_LEVEL_ENCRYPTED) == 0) {
        xnote::storage::Base::create(folder, mode, spec.name, spec.level, spec.owner);
        worker = std::make_unique<xnote::storage::BaseWorker>(folder);
    } else {
        xnote::storage::sealed::CreateSpec sealed;

        sealed.mode = mode;
        sealed.level = spec.level;
        sealed.name = spec.name;
        sealed.owner = spec.owner;
        sealed.alias = spec.alias;
        sealed.displayName = spec.displayName;
        sealed.maxFailures = spec.maxFailures;
        sealed.duress = duress_of(spec.duressAction);
        sealed.params = this->_params;
        worker = xnote::storage::BaseWorker::createSealed(folder, sealed, passphrase, duress);
    }
    // A new Notebook base starts with the templates of the starter set: once, here, never when a base is opened
    if (mode == xnote::storage::Mode::Notebook) (void)worker->submit([](xnote::storage::Repository& repository) {
        xnote::notebook::RepositoryRecords records(repository);
        xnote::notebook::Notebook notebook(records);

        xnote::notebook::Starter::seed(notebook);
        return 0;
    }).get();
    return this->adopt_(folder, std::move(worker));
}

/* ------------------------------- unlock, open ------------------------------- */

xnote::install::UnlockOutcome xnote::core::BaseOpener::unlock(const xnote::install::BaseEntry& entry, const xnote::crypto::SecureBuffer& passphrase, const bool readOnly)
{
    xnote::storage::sealed::UnlockResult result;
    xnote::install::UnlockOutcome outcome;
    std::unique_ptr<xnote::storage::BaseWorker> worker = xnote::storage::BaseWorker::unseal(entry.folder, passphrase, readOnly, result);

    if (result.counterReset) // public information only: nothing of the base
        std::cerr << "xnote: the failure counter of a base was damaged and started again at 0" << std::endl;
    if (result.status == xnote::storage::sealed::UnlockStatus::Destroyed) {
        std::error_code error;

        if (std::filesystem::exists(entry.folder, error)) { // an unknown file kept the folder: it goes too
            try {
                (void)xnote::guard::Destruct::shred(entry.folder);
            } catch (const utils::exception::IException&) {
                std::cerr << "xnote: a destroyed base left a file that could not be removed" << std::endl;
            }
        }
        outcome.status = xnote::install::UnlockStatus::Destroyed;
        return outcome;
    }
    if (result.status == xnote::storage::sealed::UnlockStatus::WrongPassphrase) {
        outcome.status = xnote::install::UnlockStatus::WrongPassphrase;
        outcome.remaining = result.remaining;
        return outcome;
    }
    outcome.opened = this->adopt_(entry.folder, std::move(worker));
    return outcome;
}

xnote::install::OpenedBase xnote::core::BaseOpener::open(const xnote::install::BaseEntry& entry, const bool readOnly)
{
    return this->adopt_(entry.folder, std::make_unique<xnote::storage::BaseWorker>(entry.folder, readOnly));
}

/* ------------------------------- lock, wipe ------------------------------- */

void xnote::core::BaseOpener::lock(const xnote::install::BaseEntry& entry)
{
    xnote::core::BaseOpener::Live live;
    std::exception_ptr failure;

    if (!this->retire_(entry.folder, live)) return;
    if (live.blobStore) live.blobStore->close(); // downloads and uploads stop, the keys are wiped
    try {
        live.worker->seal();
    } catch (...) { // the save failed: the base is closed anyway, the caller tells the page
        failure = std::current_exception();
    }
    this->keep_(std::move(live));
    if (failure) std::rethrow_exception(failure);
}

void xnote::core::BaseOpener::setListing(const xnote::install::BaseEntry& entry, const std::string& alias, const std::string& displayName, const int maxFailures)
{
    std::lock_guard<std::mutex> lock(this->_lock); // the worker never takes this lock: waiting for its job under it is safe
    const auto it = this->_live.find(entry.folder.generic_string());

    if (it == this->_live.end()) throw ErrorException(ExternalCode::ApiBaseLocked);
    it->second.worker->setListing(alias, displayName, maxFailures).get();
}

void xnote::core::BaseOpener::wipe(const xnote::install::BaseEntry& entry)
{
    xnote::core::BaseOpener::Live live;

    if (!this->retire_(entry.folder, live)) return;
    if (live.blobStore) live.blobStore->close();
    live.worker->wipe();
    this->keep_(std::move(live));
}

xnote::core::BaseOpener::~BaseOpener() noexcept
{
    std::map<std::string, xnote::core::BaseOpener::Live> live;

    {
        std::lock_guard<std::mutex> lock(this->_lock);

        live.swap(this->_live);
    }
    for (auto &[folder, one]: live) {
        if (one.blobStore) one.blobStore->close();
        one.worker->stop();
    }
}
