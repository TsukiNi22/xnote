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
##  @file HistoryRoutes.hpp
File Description:
##  History, revert, restore, trash and purge routes (docs/dev/api/M4-4D.md): the purge runs as a job
\**************************************************************/
#ifndef HISTORYROUTES_H
    #define HISTORYROUTES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>             // _cold, _hot, _nodiscard
    #include "../../server/ServerType.hpp" // xnote::server::Request, Response
    #include "../../server/Router.hpp"     // xnote::server::Router
    #include "../BackgroundJob.hpp"        // xnote::api::BackgroundJob
    #include "../Api.hpp"                  // xnote::api::Api, Publisher
    #include <functional>                  // std::function
    #include <cstdint>                     // std::uint64_t
    #include <memory>                      // std::shared_ptr
    #include <string>                      // std::string
    #include <mutex>                       // std::mutex
    #include <map>                         // std::map

namespace xnote::api { // namespace start

//----------------------------------------------------------------//
/* TYPEDEF */

// Removes the blobs no record refers to any more, returns how many (implemented by the blob store, wired by the core); called on the purge job thread
using BlobSweep = std::function<std::uint64_t(const std::string& base)>;

//----------------------------------------------------------------//
/* CLASS */

class HistoryRoutes {
    private:
        struct Job; // one purge: its state and its thread (defined in HistoryRoutes.cpp)
        const xnote::api::Api& _api;
        xnote::api::Publisher _publisher; // events `job`
        xnote::api::BlobSweep _sweep;     // none: the blobs stage removes nothing
        mutable std::mutex _lock;
        std::map<std::string, std::shared_ptr<xnote::api::HistoryRoutes::Job>> _jobs; // the last purge of each base
        std::uint64_t _counter = 0;

        // ---------- Pre-Function -------- //
        /* tools */
        _cold void run_(const std::shared_ptr<xnote::api::HistoryRoutes::Job>& job) const; // the purge job thread
        _cold void publish_(const xnote::api::HistoryRoutes::Job& job) const;
        /* routes */
        _cold _nodiscard xnote::server::Response history_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response revision_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response revert_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response trash_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response plan_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response purge_(const xnote::server::Request& request);
        _cold _nodiscard xnote::server::Response last_(const xnote::server::Request& request) const;

    public:
        // ---------- Pre-Function -------- //
        _cold void install(xnote::server::Router& router); // adds the routes; the object must outlive the router

        // ------------ Function ---------- //
        /* setter */
        _cold inline void setPublisher(xnote::api::Publisher publisher) {this->_publisher = std::move(publisher);}; // before install
        _cold inline void setSweep(xnote::api::BlobSweep sweep)         {this->_sweep = std::move(sweep);};         // before install
        _cold inline void end(void)                                     {xnote::api::joinAll(this->_jobs, this->_lock);}; // joins the purge jobs (the core calls it before the opener ends)

        // ------------ Operator ---------- //
        HistoryRoutes& operator=(const HistoryRoutes& other) = delete;
        HistoryRoutes& operator=(HistoryRoutes&& other) = delete;

        // ---------- Constructor --------- //
        HistoryRoutes(const xnote::api::Api& api): _api{api} { /* Nothing */ }; // the api outlives the routes

        HistoryRoutes(const HistoryRoutes& other) = delete;
        HistoryRoutes(HistoryRoutes&& other) = delete;

        // ----------- Destructor --------- //
        ~HistoryRoutes(); // joins the jobs
};

} // namespace end

#endif /* HISTORYROUTES_H */
