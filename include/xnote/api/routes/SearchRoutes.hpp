/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 07/12/2026 by @author Tsukini

File Name:
##  @file SearchRoutes.hpp

File Description:
##  Search, index status and rebuild routes of one base (docs/dev/api/M5-5A.md section 5): the rebuild runs as a job
\**************************************************************/

#ifndef SEARCHROUTES_H
    #define SEARCHROUTES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>             // _cold, _hot, _nodiscard
    #include "../../server/ServerType.hpp" // xnote::server::Request, Response
    #include "../../search/SearchType.hpp" // xnote::search::Result, Results
    #include "../../server/Router.hpp"     // xnote::server::Router
    #include "../BackgroundJob.hpp"        // xnote::api::BackgroundJob
    #include "../Api.hpp"                  // xnote::api::Api, Publisher
    #include <cstdint>                     // std::uint64_t
    #include <memory>                      // std::shared_ptr
    #include <string>                      // std::string
    #include <mutex>                       // std::mutex
    #include <map>                         // std::map

namespace xnote::storage { // namespace start
class BaseWorker;
class Repository;
} // namespace end

namespace xnote::api { // namespace start

//----------------------------------------------------------------//
/* CLASS */

class SearchRoutes {
    private:
        struct Job; // one rebuild: its state and its thread (defined in SearchRoutes.cpp)
        const xnote::api::Api& _api;
        xnote::api::Publisher _publisher; // events `job`
        mutable std::mutex _lock;
        mutable std::map<std::string, std::shared_ptr<xnote::api::SearchRoutes::Job>> _jobs; // the last rebuild of each base
        mutable std::uint64_t _counter = 0;

        // ---------- Pre-Function -------- //
        /* tools */
        _cold void run_(const std::shared_ptr<xnote::api::SearchRoutes::Job>& job) const; // the rebuild job thread
        _cold void publish_(const xnote::api::SearchRoutes::Job& job) const;
        _cold std::shared_ptr<xnote::api::SearchRoutes::Job> start_(const std::string& base, xnote::storage::BaseWorker* worker) const; // SearchRebuildBusy
        /* routes */
        _hot _nodiscard xnote::server::Response search_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response status_(const xnote::server::Request& request) const;
        _cold _nodiscard xnote::server::Response rebuild_(const xnote::server::Request& request) const;

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static std::string resultJson(const xnote::search::Result& result); // a result of section 5.1 of M5-5A.md
        _hot _nodiscard static std::string queryJson(const xnote::search::Results& results); // {words, tags, kinds, lang, partial}
        _hot _nodiscard static std::string baseLang(xnote::storage::Repository& repository); // the search language of a base: author.lang of its content settings, else en

        _cold void install(xnote::server::Router& router); // adds the routes; the object must outlive the router

        // ------------ Function ---------- //
        /* setter */
        _cold inline void setPublisher(xnote::api::Publisher publisher) {this->_publisher = std::move(publisher);}; // before install
        _cold inline void end(void)                                     {xnote::api::joinAll(this->_jobs, this->_lock);}; // joins the rebuild jobs (the core calls it before the opener ends)

        // ------------ Operator ---------- //
        SearchRoutes& operator=(const SearchRoutes& other) = delete;
        SearchRoutes& operator=(SearchRoutes&& other) = delete;

        // ---------- Constructor --------- //
        SearchRoutes(const xnote::api::Api& api): _api{api} { /* Nothing */ }; // the api outlives the routes

        SearchRoutes(const SearchRoutes& other) = delete;
        SearchRoutes(SearchRoutes&& other) = delete;

        // ----------- Destructor --------- //
        ~SearchRoutes(); // joins the jobs
};

} // namespace end

#endif /* SEARCHROUTES_H */
