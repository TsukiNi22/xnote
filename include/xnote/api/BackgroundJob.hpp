/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 23/12/2026 by @author Tsukini

File Name:
##  @file BackgroundJob.hpp

File Description:
##  A long work of the API on its own thread, one per base: its state, its JSON, its events
\**************************************************************/

#ifndef BACKGROUNDJOB_H
    #define BACKGROUNDJOB_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp> // _cold, _nodiscard, ExternalCode, ErrorException
    #include <string_view>     // std::string_view
    #include <cstdint>         // std::uint64_t
    #include <memory>          // std::shared_ptr
    #include <string>          // std::string
    #include <thread>          // std::thread
    #include <vector>          // std::vector
    #include <mutex>           // std::mutex, std::lock_guard
    #include <map>             // std::map

namespace xnote::storage { // namespace start
class BaseWorker;
} // namespace end

namespace xnote::api { // namespace start

struct BackgroundJob {
    std::string id;
    std::string base;
    xnote::storage::BaseWorker* worker = nullptr;
    mutable std::mutex lock; // guards state, progress, stage, result and error
    std::string state = "running"; // running, done, failed
    int progress = 0;
    std::string stage;
    std::string result; // JSON text once done
    std::string error;  // JSON text once failed
    std::thread thread;

    // ---------- Pre-Function -------- //
    /* state */
    _cold _nodiscard bool isRunning(void) const;
    _cold void advance(const std::string_view name, const int value); // the stage under way and its progress (0..100)
    _cold void succeed(const std::string& json);
    _cold void fail(void); // inside a catch block: what was thrown becomes the error

    /* json */
    _cold _nodiscard std::string toJson(const std::string_view kind) const;  // {id, kind, base, state, progress, stage, result, error}
    _cold _nodiscard std::string event(const std::string_view kind) const;   // the same without result and error

    /* tools */
    _cold void awaitSave(void) const; // the base of the worker is written (StorageIo after 15 s)

    // ------------ Function ---------- //
    _cold inline void join(void) {if (this->thread.joinable()) this->thread.join();}; // nothing when the thread never started
};

//----------------------------------------------------------------//
/* FUNCTION */

// Gives the job its id and keeps it as the one of its base; throws `busy` while the last one still runs
template <typename Job>
void enlist(std::map<std::string, std::shared_ptr<Job>>& jobs, const std::shared_ptr<Job>& job, const std::string_view prefix, std::uint64_t& counter, const utils::exception::ExternalCode busy)
{
    const auto found = jobs.find(job->base);

    if (found != jobs.end()) {
        if (found->second->isRunning()) throw utils::exception::ErrorException(busy);
        found->second->join(); // it only has its last event to publish
    }
    job->id = std::string(prefix) + std::to_string(++counter);
    jobs[job->base] = job;
}

// Waits for every job, without the lock of the map held
template <typename Job>
void joinAll(const std::map<std::string, std::shared_ptr<Job>>& jobs, std::mutex& lock)
{
    std::vector<std::shared_ptr<Job>> all;

    {
        std::lock_guard<std::mutex> held(lock);

        for (const auto &[_, job]: jobs)
            all.push_back(job);
    }
    for (const std::shared_ptr<Job>& job: all)
        job->join();
}

} // namespace end
#endif /* BACKGROUNDJOB_H */
