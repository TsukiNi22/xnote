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
##  @file BaseStore.hpp

File Description:
##  IRecordStore of an open base: the Notebook kinds are written through the Notebook service, the others straight to the repository
\**************************************************************/

#ifndef BASESTORE_H
    #define BASESTORE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>                   // _cold, _hot, _nodiscard, utils::exception::ErrorException
    #include "../../storage/BaseWorker.hpp"      // xnote::storage::BaseWorker
    #include "../../notebook/Notebook.hpp"       // xnote::notebook::Notebook
    #include "../../api/IWorkerAccess.hpp"       // xnote::api::IWorkerAccess
    #include "../../api/IRecordStore.hpp"        // xnote::api::IRecordStore
    #include "../../api/WorkerStore.hpp"         // xnote::api::WorkerStore
    #include <type_traits>                       // std::invoke_result_t
    #include <utility>                           // std::move
    #include <chrono>                            // std::chrono::seconds
    #include <future>                            // std::future_status

namespace xnote::core { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// What the API writes to: reads and the other kinds go to the worker as they are (WorkerStore), the writes of a Notebook base
// for the kinds of the mode run as one job of the worker thread through notebook::Notebook (validation, [[links]] edges)
class BaseStore final: public xnote::api::IRecordStore, public xnote::api::IWorkerAccess {
    private:
        xnote::storage::BaseWorker& _worker;
        xnote::api::WorkerStore _plain;
        std::chrono::seconds _timeout;

        // ------------ Function ---------- //
        /* tools */
        _hot _nodiscard inline bool routed_(const std::string& kind) const {return this->_worker.getBase().getMode() == xnote::storage::Mode::Notebook && xnote::notebook::Notebook::isKind(kind);}; // a write of this kind goes through the Notebook

        template<typename Fn, typename R = std::invoke_result_t<Fn, xnote::storage::Repository&>>
        _hot R run_(Fn fn) const // same wait as WorkerStore: ApiTimeout after the limit
        {
            std::future<R> result = this->_worker.submit(std::move(fn));
            if (result.wait_for(this->_timeout) != std::future_status::ready) _unlikely
                throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiTimeout, "no answer of the base worker");
            return result.get();
        };

    public:
        // ---------- Pre-Function -------- //
        _hot xnote::storage::Record create(const std::string& kind, const std::string& id, const std::string& data, const xnote::storage::Author& author) override;
        _hot xnote::storage::Record update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op = xnote::storage::Op::Update) override;
        _hot xnote::storage::Record remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author) override;

        // ------------ Function ---------- //
        _hot _nodiscard std::optional<xnote::storage::Record> get(const std::string& kind, const std::string& id) const override {return this->_plain.get(kind, id);};
        _hot _nodiscard xnote::storage::Page list(const xnote::storage::Query& query) const override                             {return this->_plain.list(query);};

        _hot _nodiscard std::vector<xnote::storage::Edge> getBacklinks(const xnote::storage::Ref& to) const override {return this->_plain.getBacklinks(to);};

        /* setter */
        _cold void setListener(std::function<void(const xnote::storage::Change&)> listener) override {this->_plain.setListener(std::move(listener));};
        _hot _nodiscard xnote::storage::BaseWorker& getWorker(void) const override                   {return this->_worker;};

        // ------------ Operator ---------- //
        BaseStore& operator=(const BaseStore& other) = delete;
        BaseStore& operator=(BaseStore&& other) = delete;

        // ---------- Constructor --------- //
        BaseStore(xnote::storage::BaseWorker& worker, const std::chrono::seconds timeout = std::chrono::seconds(15)): _worker{worker}, _plain{worker, timeout}, _timeout{timeout} { /* Nothing */ }; // the worker outlives the store
        BaseStore(const BaseStore& other) = delete;
        BaseStore(BaseStore&& other) = delete;

        // ----------- Destructor --------- //
        ~BaseStore() override = default;
};

} // namespace end

#endif /* BASESTORE_H */
