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
##  @file BackgroundJob.cpp

File Description:
##  State, JSON and waits of a long work of the API
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/api/BackgroundJob.hpp"
#include "xnote/api/wire/Errors.hpp"
#include "xnote/api/wire/Json.hpp"
#include <string_view>
#include <chrono>
#include <string>
#include <thread>
#include <mutex>

/* ------------------------------- helpers ------------------------------- */

namespace {

// {"id", "kind", "base", "state", "progress", "stage" without the closing brace (the lock is held by the caller)
std::string head(const xnote::api::BackgroundJob& job, const std::string_view kind)
{
    using xnote::api::Json;

    return "{\"id\":" + Json::escape(job.id) + ",\"kind\":" + Json::escape(kind) + ",\"base\":" + Json::escape(job.base) + ",\"state\":" + Json::escape(job.state)
        + ",\"progress\":" + std::to_string(job.progress) + ",\"stage\":" + Json::escape(job.stage);
}

}

/* ------------------------------- state ------------------------------- */

bool xnote::api::BackgroundJob::isRunning(void) const
{
    std::lock_guard<std::mutex> held(this->lock);

    return this->state == "running";
}

void xnote::api::BackgroundJob::advance(const std::string_view name, const int value)
{
    std::lock_guard<std::mutex> held(this->lock);

    this->stage = name;
    this->progress = value;
}

void xnote::api::BackgroundJob::succeed(const std::string& json)
{
    std::lock_guard<std::mutex> held(this->lock);

    this->result = json;
    this->state = "done";
    this->progress = 100;
}

void xnote::api::BackgroundJob::fail(void)
{
    xnote::api::Failure failure;

    try {
        throw;
    } catch (const utils::exception::IException& e) {
        failure = xnote::api::Errors::describe(e);
    } catch (...) { /* the default: server.internal */ }
    std::lock_guard<std::mutex> held(this->lock);

    this->error = "{\"code\":" + xnote::api::Json::escape(failure.code) + ",\"message\":" + xnote::api::Json::escape(failure.message) + ",\"info\":" + (failure.info.empty() ? std::string("null") : failure.info) + "}";
    this->state = "failed";
}

/* ------------------------------- json ------------------------------- */

std::string xnote::api::BackgroundJob::toJson(const std::string_view kind) const
{
    std::lock_guard<std::mutex> held(this->lock);

    return head(*this, kind) + ",\"result\":" + (this->result.empty() ? std::string("null") : this->result) + ",\"error\":" + (this->error.empty() ? std::string("null") : this->error) + "}";
}

std::string xnote::api::BackgroundJob::event(const std::string_view kind) const
{
    std::lock_guard<std::mutex> held(this->lock);

    return head(*this, kind) + "}";
}

/* ------------------------------- tools ------------------------------- */

void xnote::api::BackgroundJob::awaitSave(void) const
{
    xnote::storage::BaseWorker* owner = this->worker;

    for (int wait = 0; wait < 300; ++wait) { // a sealed base: the worker saves 250 ms after the change; an Open base is never dirty
        if (!owner->submit([owner](xnote::storage::Repository&) {return owner->getBase().isDirty();}).get()) return;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "the base was not saved");
}

void xnote::api::BackgroundJob::join(void)
{
    if (this->thread.joinable()) this->thread.join();
}
