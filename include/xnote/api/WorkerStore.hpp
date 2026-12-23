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
##  @file WorkerStore.hpp

File Description:
##  IRecordStore on a BaseWorker: each call is a job of the worker thread
\**************************************************************/

#ifndef WORKERSTORE_H
    #define WORKERSTORE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>                // _cold, _hot, _nodiscard, utils::exception::ErrorException
    #include "../storage/BaseWorker.hpp"      // xnote::storage::BaseWorker
    #include "IWorkerAccess.hpp"              // xnote::api::IWorkerAccess
    #include "IRecordStore.hpp"               // xnote::api::IRecordStore
    #include <type_traits>                    // std::invoke_result_t
    #include <utility>                        // std::move
    #include <chrono>                         // std::chrono::seconds
    #include <future>                         // std::future_status

namespace xnote::api { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class WorkerStore final: public xnote::api::IRecordStore, public xnote::api::IWorkerAccess {
    private:
        xnote::storage::BaseWorker& _worker;
        std::chrono::seconds _timeout;

        // ------------ Function ---------- //
        /* tools */
        template<typename Fn, typename R = std::invoke_result_t<Fn, xnote::storage::Repository&>>
        _hot R run_(Fn fn) const // the worker owns the connection: the call waits for its turn (ApiTimeout after the limit)
        {
            std::future<R> result = this->_worker.submit(std::move(fn));

            if (result.wait_for(this->_timeout) != std::future_status::ready) _unlikely
                throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiTimeout, "no answer of the base worker");
            return result.get();
        };

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard std::optional<xnote::storage::Record> get(const std::string& kind, const std::string& id) const override;
        _hot _nodiscard xnote::storage::Page list(const xnote::storage::Query& query) const override;
        _hot _nodiscard std::vector<xnote::storage::Edge> getBacklinks(const xnote::storage::Ref& to) const override;
        _hot xnote::storage::Record create(const std::string& kind, const std::string& id, const std::string& data, const xnote::storage::Author& author) override;
        _hot xnote::storage::Record update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op = xnote::storage::Op::Update) override;
        _hot xnote::storage::Record remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author) override;

        // ------------ Function ---------- //
        /* setter */
        _cold void setListener(std::function<void(const xnote::storage::Change&)> listener) override {this->_worker.setListener(std::move(listener));};
        _hot _nodiscard xnote::storage::BaseWorker& getWorker(void) const override                   {return this->_worker;};

        // ------------ Operator ---------- //
        WorkerStore& operator=(const WorkerStore& other) = delete;
        WorkerStore& operator=(WorkerStore&& other) = delete;

        // ---------- Constructor --------- //
        WorkerStore(xnote::storage::BaseWorker& worker, const std::chrono::seconds timeout = std::chrono::seconds(15)): _worker{worker}, _timeout{timeout} { /* Nothing */ }; // the worker outlives the store

        WorkerStore(const WorkerStore& other) = delete;
        WorkerStore(WorkerStore&& other) = delete;

        // ----------- Destructor --------- //
        ~WorkerStore() override = default;
};

} // namespace end
#endif /* WORKERSTORE_H */
