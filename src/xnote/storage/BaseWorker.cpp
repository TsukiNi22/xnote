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
#include <functional>
#include <filesystem>
#include <stop_token>
#include <exception>
#include <utility>
#include <future>
#include <memory>
#include <thread>
#include <vector>
#include <mutex>

xnote::storage::BaseWorker::BaseWorker(const std::filesystem::path& folder, const bool read_only)
: _base{folder}
{
    std::promise<void> opened;
    std::future<void> result = opened.get_future();

    this->_thread = std::jthread([this, read_only, &opened](std::stop_token stoken) {
        try {
            this->_base.open(read_only);
            this->_repository = std::make_unique<xnote::storage::Repository>(this->_base);
        } catch (...) {
            opened.set_exception(std::current_exception());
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

xnote::storage::BaseWorker::BaseWorker(const std::filesystem::path& folder, std::function<void(xnote::storage::Base&)> opener)
: _base{folder}
{
    /* Nothing */
}

xnote::storage::BaseWorker::~BaseWorker() noexcept
{
    this->stop();
}

void xnote::storage::BaseWorker::loop_(std::stop_token stoken)
{
    while (true) {
        std::function<void(void)> job;

        {
            std::unique_lock<std::mutex> lock(this->_lock);

            this->_wake.wait(lock, stoken, [this](void) {return !this->_jobs.empty();});
            if (this->_jobs.empty()) break; // stop requested and nothing left
            job = std::move(this->_jobs.front());
            this->_jobs.pop_front();
        }
        job();
        this->publish_();
    }
    this->_repository.reset();
    this->_base.close();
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

void xnote::storage::BaseWorker::push_(std::function<void(void)> job)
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

void xnote::storage::BaseWorker::setListener(std::function<void(const xnote::storage::Change&)> listener)
{
    std::lock_guard lock(this->_lock);

    this->_listener = std::move(listener);
}

/* ------------------------------- sealed base ------------------------------- */

void xnote::storage::BaseWorker::seal(void)
{
    /* Nothing */
}

void xnote::storage::BaseWorker::wipe(void) noexcept
{
    /* Nothing */
}

std::unique_ptr<xnote::storage::BaseWorker> xnote::storage::BaseWorker::unseal(const std::filesystem::path& folder, const xnote::crypto::SecureBuffer& passphrase, const bool read_only, xnote::storage::sealed::UnlockResult& result)
{
    /* Nothing */
    return {};
}

std::unique_ptr<xnote::storage::BaseWorker> xnote::storage::BaseWorker::createSealed(const std::filesystem::path& folder, const xnote::storage::sealed::CreateSpec& spec, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress)
{
    /* Nothing */
    return {};
}
