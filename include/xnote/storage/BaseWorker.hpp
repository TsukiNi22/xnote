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
    #include <utils/utils.hpp>    // _cold, _hot
    #include "StorageType.hpp"    // xnote::storage::Change
    #include "Repository.hpp"     // xnote::storage::Repository
    #include "Base.hpp"           // xnote::storage::Base
    #include <condition_variable> // std::condition_variable
    #include <type_traits>        // std::invoke_result_t
    #include <functional>         // std::function
    #include <filesystem>         // std::filesystem::path
    #include <future>             // std::future
    #include <memory>             // std::unique_ptr
    #include <thread>             // std::jthread, std::stop_token
    #include <deque>              // std::deque
    #include <mutex>              // std::mutex

namespace xnote::storage { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// One per open base: the services never touch the connection, they submit jobs (message passing)
class BaseWorker {
    private:
        xnote::storage::Base _base;
        std::unique_ptr<xnote::storage::Repository> _repository;
        std::function<void(const xnote::storage::Change&)> _listener;
        std::deque<std::function<void(void)>> _jobs;
        mutable std::mutex _lock;
        std::condition_variable _wake;
        std::jthread _thread;

        // ---------- Pre-Function -------- //
        void loop_(std::stop_token stoken); // run the jobs in order, then publish the changes of each one
        void push_(std::function<void(void)> job); // StorageBaseClosed once stopped

    public:
        // ---------- Pre-Function -------- //
        _cold void stop(void) noexcept; // finish the queued jobs, close the base
        _cold void setListener(std::function<void(const xnote::storage::Change&)> listener); // called on the worker thread after each committed write

        // ------------ Function ---------- //
        // Run fn(repository) on the worker thread, after the jobs already queued; the future holds its result or its exception
        template<typename Fn, typename R = std::invoke_result_t<Fn, xnote::storage::Repository&>>
        _hot std::future<R> submit(Fn fn) {return {};};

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
