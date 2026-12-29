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
##  @file BaseWorker.hpp

File Description:
##  Thread owning an open base: runs the jobs on its repository in order
\**************************************************************/

#ifndef BASEWORKER_H
    #define BASEWORKER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>       // _cold, _hot
    #include "sealed/SealedType.hpp" // xnote::storage::sealed::CreateSpec, xnote::storage::sealed::UnlockResult
    #include "StorageType.hpp"       // xnote::storage::Change
    #include "Repository.hpp"        // xnote::storage::Repository
    #include "Base.hpp"              // xnote::storage::Base
    #include <condition_variable>    // std::condition_variable_any
    #include <type_traits>           // std::invoke_result_t, std::is_void_v
    #include <functional>            // std::function
    #include <filesystem>            // std::filesystem::path
    #include <stop_token>            // std::stop_source, std::stop_token
    #include <exception>             // std::current_exception, std::exception_ptr
    #include <utility>               // std::move
    #include <atomic>                // std::atomic
    #include <string>                // std::string
    #include <future>                // std::future, std::promise
    #include <memory>                // std::unique_ptr, std::shared_ptr
    #include <thread>                // std::jthread, std::thread::id
    #include <vector>                // std::vector
    #include <deque>                 // std::deque
    #include <mutex>                 // std::mutex

namespace xnote::storage { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// One per open base: the services never touch the connection, they submit jobs (message passing)
class BaseWorker {
    private:
        xnote::storage::Base _base;
        std::unique_ptr<xnote::storage::Repository> _repository;
        std::function<void(const xnote::storage::Change&)> _listener;
        std::deque<std::function<void(const bool)>> _jobs; // true: cancelled by a wipe (the caller gets StorageBaseClosed)
        std::atomic<bool> _wipeNow = false; // wipe(): the loop ends without a save
        std::exception_ptr _sealError; // error of the last save of a sealed base (seal() throws it)
        std::vector<std::shared_ptr<std::promise<void>>> _flushes; // flush() waiting for the next save (worker thread only)
        std::atomic<bool> _saveFailed = false; // the last save of a sealed base failed: a change is not on disk
        mutable std::mutex _lock;
        std::mutex _stopLock; // one stop() joins, the others wait for it
        bool _stopped = false; // no job accepted anymore (under _lock)
        bool _indexing = false; // the search index is building (migration 3, a crash in a rebuild, a job that marked it; read at open and after each job): a step of it whenever no job waits (worker thread only)
        std::condition_variable_any _wake; // a job or the stop request
        std::stop_source _stop; // of the thread, usable beside a join
        std::thread::id _threadId; // of the thread, fixed once started
        std::jthread _thread;

        // ---------- Pre-Function -------- //
        void loop_(std::stop_token stoken); // run the jobs in order, then publish the changes of each one; a sealed base saves SAVE_DELAY_MS after a write, a failed save is tried again later (backoff); the queue is emptied before the end
        void finish_(void); // end of loop_: after wipe() the queued jobs cancelled and no save, else the last save (_sealError); then closed
        void push_(std::function<void(const bool)> job); // StorageBaseClosed once stopped
        _nodiscard static std::exception_ptr closed_(void); // StorageBaseClosed, for a cancelled job
        void publish_(void) noexcept; // the changes of the last job to the listener
        void settle_(const std::exception_ptr& error) noexcept; // answer the waiting flush(): saved, or the error
        void index_(void) noexcept; // one step of the search index fill; at its end a sealed base saves (its steps alone never arm a save)

        // ---------- Constructor --------- //
        BaseWorker(const std::filesystem::path& folder, std::function<void(xnote::storage::Base&)> opener); // opener(base) on the new thread (its error is thrown here): the sealed factories

    public:
        // ---------- Pre-Function -------- //
        _cold void stop(void) noexcept; // finish the queued jobs, close the base (from a job: the loop ends after it); a sealed base saves first, an error is lost: use seal()
        _cold void seal(void); // lock of a sealed base: finish the queued jobs, save, wipe, close; StorageIo when the save failed (closed anyway)
        _cold void wipe(void) noexcept; // panic: the queued jobs get StorageBaseClosed, no save, wipe, close
        _cold _nodiscard static std::unique_ptr<xnote::storage::BaseWorker> unseal(const std::filesystem::path& folder, const xnote::crypto::SecureBuffer& passphrase, const bool read_only, xnote::storage::sealed::UnlockResult& result); // Base::unseal on the new thread; nullptr unless result.status is Opened
        _cold _nodiscard static std::unique_ptr<xnote::storage::BaseWorker> createSealed(const std::filesystem::path& folder, const xnote::storage::sealed::CreateSpec& spec, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress); // Base::createSealed on the new thread, the new base open
        _hot _nodiscard std::future<void> flush(void); // ready once everything written by the jobs already queued is on disk (at once for a clear base); holds the error of a failed save, which is tried again at once
        _cold _nodiscard std::future<void> setListing(const std::string& alias, const std::string& display_name, const int max_failures); // Base::setListing as a job (saved with the next save)
        _cold void setListener(std::function<void(const xnote::storage::Change&)> listener); // called on the worker thread after each committed write

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline const xnote::storage::Base& getBase(void) const {return this->_base;}; // folder, kind, mode, name, read-only: fixed while open
        _hot _nodiscard inline bool isSaveFailed(void) const                   {return this->_saveFailed.load();};

        // Run fn(repository) on the worker thread, after the jobs already queued; the future holds its result or its exception
        // (never wait for it from a job: the worker would wait for itself)
        template<typename Fn, typename R = std::invoke_result_t<Fn, xnote::storage::Repository&>>
        _hot std::future<R> submit(Fn fn)
        {
            std::shared_ptr<std::promise<R>> promise = std::make_shared<std::promise<R>>();
            std::future<R> result = promise->get_future();

            this->push_([this, promise, fn](const bool cancel) mutable {
                if (cancel) {
                    promise->set_exception(xnote::storage::BaseWorker::closed_());
                    return;
                }
                try {
                    if constexpr (std::is_void_v<R>) {
                        fn(*this->_repository);
                        promise->set_value();
                    } else promise->set_value(fn(*this->_repository));
                } catch (...) {
                    promise->set_exception(std::current_exception());
                }
            });
            return result;
        };

        // Run fn(base) on the worker thread (the blobs table, the key of a sealed base); same rules as submit()
        template<typename Fn, typename R = std::invoke_result_t<Fn, xnote::storage::Base&>>
        _hot std::future<R> submitBase(Fn fn)
        {
            std::shared_ptr<std::promise<R>> promise = std::make_shared<std::promise<R>>();
            std::future<R> result = promise->get_future();

            this->push_([this, promise, fn](const bool cancel) mutable {
                if (cancel) {
                    promise->set_exception(xnote::storage::BaseWorker::closed_());
                    return;
                }
                try {
                    if constexpr (std::is_void_v<R>) {
                        fn(this->_base);
                        promise->set_value();
                    } else promise->set_value(fn(this->_base));
                } catch (...) {
                    promise->set_exception(std::current_exception());
                }
            });
            return result;
        };

        // ------------ Operator ---------- //
        BaseWorker& operator=(const BaseWorker& other) = delete;
        BaseWorker& operator=(BaseWorker&& other) = delete;

        // ---------- Constructor --------- //
        BaseWorker(const std::filesystem::path& folder, const bool read_only = false); // open the base on the new thread (its error is thrown here)

        BaseWorker(const BaseWorker& other) = delete;
        BaseWorker(BaseWorker&& other) = delete;

        // ----------- Destructor --------- //
        ~BaseWorker() noexcept; // stop
};

} // namespace end
#endif /* BASEWORKER_H */
