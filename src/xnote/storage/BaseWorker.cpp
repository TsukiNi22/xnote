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
##  @file BaseWorker.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/storage/IndexFill.hpp"
#include <functional>
#include <filesystem>
#include <stop_token>
#include <algorithm>
#include <exception>
#include <optional>
#include <utility>
#include <chrono>
#include <string>
#include <future>
#include <memory>
#include <thread>
#include <vector>
#include <deque>
#include <mutex>

namespace {

constexpr std::chrono::milliseconds SAVE_RETRY_MAX(30000); // longest wait between two tries of a failed save
constexpr std::chrono::milliseconds INDEX_STEP(50); // budget of one step of the search index fill (one batch at least): the requests run between two

}

xnote::storage::BaseWorker::BaseWorker(const std::filesystem::path& folder, const bool read_only)
: BaseWorker(folder, [read_only](xnote::storage::Base& base) {base.open(read_only);})
{
    /* Nothing */
}

xnote::storage::BaseWorker::BaseWorker(const std::filesystem::path& folder, std::function<void(xnote::storage::Base&)> opener)
: _base{folder}
{
    std::promise<void> opened;
    std::future<void> result = opened.get_future();

    this->_thread = std::jthread([this, &opener, &opened](std::stop_token stoken) {
        try {
            opener(this->_base);
            if (this->_base.isOpen()) {
                this->_repository = std::make_unique<xnote::storage::Repository>(this->_base);
                this->_indexing = !this->_base.isReadOnly() && xnote::storage::IndexFill::building(this->_base.getHandle());
            }
        } catch (...) {
            opened.set_exception(std::current_exception());
            return;
        }
        if (!this->_repository) { // a sealed base that did not open (wrong passphrase, destroyed)
            {
                std::lock_guard lock(this->_lock);

                this->_stopped = true;
            }
            opened.set_value();
            return;
        }
        opened.set_value();
        this->loop_(stoken);
    });
    this->_stop = this->_thread.get_stop_source();
    this->_threadId = this->_thread.get_id();
    try {
        result.get();
    } catch (...) {
        this->_thread.join();
        throw;
    }
}

xnote::storage::BaseWorker::~BaseWorker() noexcept
{
    this->stop();
}

void xnote::storage::BaseWorker::loop_(std::stop_token stoken)
{
    const std::chrono::milliseconds window(xnote::storage::sealed::SAVE_DELAY_MS);
    std::optional<std::chrono::steady_clock::time_point> due; // armed save of a sealed base
    std::chrono::milliseconds retry = window; // wait before trying a failed save again, doubled up to SAVE_RETRY_MAX

    while (true) {
        std::function<void(const bool)> job;

        {
            std::unique_lock<std::mutex> lock(this->_lock);
            const std::function<bool(void)> ready = [this](void) {return !this->_jobs.empty() || this->_wipeNow.load();};
            const bool saveDue = due && std::chrono::steady_clock::now() >= *due;

            if (this->_indexing && !saveDue && !ready() && !stoken.stop_requested()) { // idle: the index fill goes on
                lock.unlock();
                this->index_();
                if (!this->_indexing && !due && this->_base.isDirty()) due = std::chrono::steady_clock::now() + window;
                continue;
            }
            if (due) (void)this->_wake.wait_until(lock, stoken, *due, ready);
            else (void)this->_wake.wait(lock, stoken, ready);
            if (this->_wipeNow.load()) break;
            if (due && std::chrono::steady_clock::now() >= *due) { // the window is over, before any later job
                lock.unlock();
                try {
                    this->_base.save();
                    due.reset();
                    retry = window;
                    this->_saveFailed.store(false);
                    this->settle_(nullptr);
                } catch (...) { // still dirty (a reader holding the file, a full disk): tried again later, seal() reports a last failure
                    retry = std::min<std::chrono::milliseconds>(retry * 2, SAVE_RETRY_MAX);
                    due = std::chrono::steady_clock::now() + retry;
                    this->_saveFailed.store(true);
                    this->settle_(std::current_exception());
                }
                continue;
            }
            if (this->_jobs.empty()) break; // stop requested and nothing left
            job = std::move(this->_jobs.front());
            this->_jobs.pop_front();
        }
        job(false);
        this->publish_();
        if (!this->_indexing && !this->_base.isReadOnly()) { // a job marked the index to build (a rebuild route, a damaged index)
            try {
                this->_indexing = xnote::storage::IndexFill::building(this->_base.getHandle());
            } catch (...) { /* the next job looks again */ }
        }
        if (!due && this->_base.isDirty())
            due = std::chrono::steady_clock::now() + window;
        if (!this->_flushes.empty() && this->_saveFailed.load()) due = std::chrono::steady_clock::now(); // a caller waits: no backoff
    }
    this->finish_();
}

void xnote::storage::BaseWorker::finish_(void)
{
    std::deque<std::function<void(const bool)>> cancelled;

    if (this->_wipeNow.load()) {
        {
            std::lock_guard lock(this->_lock);

            cancelled.swap(this->_jobs);
        }
        for (std::function<void(const bool)>& left: cancelled)
            left(true);
        this->settle_(xnote::storage::BaseWorker::closed_());
        this->_repository.reset();
        this->_base.wipe();
        return;
    }
    try {
        this->_base.save();
    } catch (...) {
        this->_sealError = std::current_exception();
    }
    this->settle_(this->_sealError);
    this->_repository.reset();
    this->_base.close();
}

void xnote::storage::BaseWorker::index_(void) noexcept
{
    try {
        if (!xnote::storage::IndexFill::building(this->_base.getHandle())) this->_indexing = false; // a rebuild job ended it first
        else if (xnote::storage::IndexFill::rebuild(this->_base.getHandle(), INDEX_STEP) >= 100) this->_indexing = false;
    } catch (...) { // a full disk, a damaged index: the fill stops, the next open resumes it (search says building, a rebuild job can retry)
        this->_indexing = false;
    }
}

void xnote::storage::BaseWorker::publish_(void) noexcept
{
    std::function<void(const xnote::storage::Change&)> listener;
    std::vector<xnote::storage::Change> changes = this->_repository->takeChanges();

    if (changes.empty()) return;
    {
        std::lock_guard lock(this->_lock);

        listener = this->_listener;
    }
    if (!listener) return;
    for (const xnote::storage::Change& change: changes) {
        try {
            listener(change);
        } catch (...) {} // a listener error never stops the worker
    }
}

void xnote::storage::BaseWorker::settle_(const std::exception_ptr& error) noexcept
{
    for (const std::shared_ptr<std::promise<void>>& promise: this->_flushes) {
        try {
            if (error) promise->set_exception(error);
            else promise->set_value();
        } catch (...) {} // nobody waits for it anymore
    }
    this->_flushes.clear();
}

std::future<void> xnote::storage::BaseWorker::flush(void)
{
    std::shared_ptr<std::promise<void>> promise = std::make_shared<std::promise<void>>();
    std::future<void> result = promise->get_future();

    this->push_([this, promise](const bool cancel) {
        if (cancel) {
            promise->set_exception(xnote::storage::BaseWorker::closed_());
            return;
        }
        try {
            if (!this->_base.isDirty()) promise->set_value();
            else this->_flushes.push_back(promise);
        } catch (...) {
            promise->set_exception(std::current_exception());
        }
    });
    return result;
}

void xnote::storage::BaseWorker::push_(std::function<void(const bool)> job)
{
    {
        std::lock_guard lock(this->_lock);

        if (this->_stopped) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseClosed);
        this->_jobs.push_back(std::move(job));
    }
    this->_wake.notify_one();
}

void xnote::storage::BaseWorker::stop(void) noexcept
{
    {
        std::lock_guard lock(this->_lock);

        this->_stopped = true;
    }
    (void)this->_stop.request_stop();
    this->_wake.notify_all();
    if (std::this_thread::get_id() == this->_threadId) return; // from a job: the loop ends after it

    std::lock_guard stopLock(this->_stopLock);

    if (this->_thread.joinable())
        this->_thread.join();
}

std::exception_ptr xnote::storage::BaseWorker::closed_(void)
{
    try {
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseClosed, "the base was wiped");
    } catch (...) {
        return std::current_exception(); // libutils exceptions cannot be copied (no make_exception_ptr)
    }
}

void xnote::storage::BaseWorker::setListener(std::function<void(const xnote::storage::Change&)> listener)
{
    std::lock_guard lock(this->_lock);

    this->_listener = std::move(listener);
}

/* ------------------------------- sealed base ------------------------------- */

void xnote::storage::BaseWorker::seal(void)
{
    std::exception_ptr error;

    this->stop();
    error = std::exchange(this->_sealError, nullptr);
    if (error) _unlikely
        std::rethrow_exception(error);
}

void xnote::storage::BaseWorker::wipe(void) noexcept
{
    this->_wipeNow.store(true);
    this->stop();
}

std::future<void> xnote::storage::BaseWorker::setListing(const std::string& alias, const std::string& display_name, const int max_failures)
{
    std::shared_ptr<std::promise<void>> promise = std::make_shared<std::promise<void>>();
    std::future<void> result = promise->get_future();

    this->push_([this, promise, alias, display_name, max_failures](const bool cancel) {
        if (cancel) {
            promise->set_exception(xnote::storage::BaseWorker::closed_());
            return;
        }
        try {
            this->_base.setListing(alias, display_name, max_failures);
            promise->set_value();
        } catch (...) {
            promise->set_exception(std::current_exception());
        }
    });
    return result;
}

std::unique_ptr<xnote::storage::BaseWorker> xnote::storage::BaseWorker::unseal(const std::filesystem::path& folder, const xnote::crypto::SecureBuffer& passphrase, const bool read_only, xnote::storage::sealed::UnlockResult& result)
{
    std::unique_ptr<xnote::storage::BaseWorker> worker(new xnote::storage::BaseWorker(folder, [&passphrase, read_only, &result](xnote::storage::Base& base) {
        result = base.unseal(passphrase, read_only);
    }));

    if (result.status != xnote::storage::sealed::UnlockStatus::Opened) return nullptr;
    return worker;
}

std::unique_ptr<xnote::storage::BaseWorker> xnote::storage::BaseWorker::createSealed(const std::filesystem::path& folder, const xnote::storage::sealed::CreateSpec& spec, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress)
{
    return std::unique_ptr<xnote::storage::BaseWorker>(new xnote::storage::BaseWorker(folder, [&spec, &passphrase, duress](xnote::storage::Base& base) {
        base.createSealed(spec, passphrase, duress);
    }));
}
