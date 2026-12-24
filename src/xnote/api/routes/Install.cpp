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
##  @file Install.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Targets.hpp"
#include "xnote/install/wizard/Wizard.hpp"
#include "xnote/install/wizard/Roles.hpp"
#include "xnote/api/routes/BasesBody.hpp"
#include "xnote/install/BaseCatalog.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/api/wire/Errors.hpp"
#include "xnote/api/wire/Json.hpp"
#include "xnote/api/wire/Wire.hpp"
#include "xnote/api/Api.hpp"
#include <system_error>
#include <shared_mutex>
#include <string_view>
#include <filesystem>
#include <optional>
#include <utility>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <vector>
#include <thread>
#include <mutex>

namespace fs = std::filesystem;
using utils::exception::ErrorException;
using utils::exception::ExternalCode;

namespace {

std::string u8(const fs::path& path)
{
    const std::u8string text = path.generic_u8string();

    return std::string(text.begin(), text.end());
}

std::string flag(const bool value)
{
    return value ? "true" : "false";
}

std::string opt_text(const std::string& text)
{
    return text.empty() ? "null" : xnote::api::Json::escape(text);
}

}

/* ------------------------------- job ------------------------------- */

struct xnote::api::Api::Job {
    std::string id;
    mutable std::mutex lock;
    std::string state = "running"; // running, done, failed
    int progress = 0;
    std::string stage = "folder";
    std::optional<xnote::install::WizardResult> result;
    std::string error; // the JSON object of the error, empty while there is none
    std::jthread thread; // last member: joined first
};

namespace {

std::string new_id(void)
{
    static const char HEX[] = "0123456789abcdef";
    std::random_device device;
    std::string id = "j-";

    for (int i = 0; i < 12; i++)
        id += HEX[device() % 16];
    return id;
}

std::string result_json(const xnote::install::WizardResult& result)
{
    std::string out = "{\"target\":" + xnote::api::Json::escape(u8(result.target)) + ",\"binaries\":[";

    for (std::size_t i = 0; i < result.binaries.size(); i++) {
        if (i > 0) out += ",";
        out += "{\"os\":" + xnote::api::Json::escape(result.binaries[i].os) + ",\"path\":" + xnote::api::Json::escape(u8(result.binaries[i].path)) + ",\"skipped\":" + flag(result.binaries[i].skipped) + "}";
    }
    out += "],\"base\":{\"alias\":" + xnote::api::Json::escape(result.base.alias) + ",\"displayName\":" + opt_text(result.base.displayName);
    out += ",\"mode\":" + xnote::api::Json::escape(result.base.mode) + ",\"level\":" + std::to_string(result.base.level) + ",\"folder\":" + xnote::api::Json::escape(result.folder) + "}";
    out += ",\"launch\":" + xnote::api::Json::escape(u8(result.launch)) + "}";
    return out;
}

} // namespace

/* ------------------------------- tools ------------------------------- */

void xnote::api::Api::mainOnly_(void) const
{
    if (this->_install.wizard == nullptr || this->_install.targets == nullptr) throw ErrorException(ExternalCode::ServerNotFound);
    if (this->_install.role != xnote::install::AppRole::Main) throw ErrorException(ExternalCode::InstallRoleRefused);
}

namespace {

xnote::install::WizardRequest wizard_request(const xnote::api::Json& json, const xnote::api::BasesBodyParts& parts, const bool withoutSecrets)
{
    xnote::install::WizardRequest request;
    const std::optional<std::string> os = xnote::api::BasesBody::optString(json, "os");

    if (json.has("target") && json.getRaw("target").value_or("null") != "null") { // a check may leave it out (partial); a run always has it (its check refuses an empty one)
        if (!json.isObject("target")) throw ErrorException(ExternalCode::ApiBadRequest, "target");
        const xnote::api::Json target = xnote::api::Json::parse(json.getRaw("target").value_or("{}"), 4096);
        const std::optional<std::string> path = target.getString("path");

        if (!path || path->empty() || path->size() > 4096) throw ErrorException(ExternalCode::ApiBadRequest, "target.path");
        request.target = fs::path(std::u8string(path->begin(), path->end()));
        request.targetKind = target.getString("kind").value_or("folder");
    }
    if (os) {
        if (*os == "linux") request.os = xnote::install::TargetOs::Linux;
        else if (*os == "windows") request.os = xnote::install::TargetOs::Windows;
        else if (*os == "both") request.os = xnote::install::TargetOs::Both;
        else throw ErrorException(ExternalCode::ApiBadRequest, "os");
    }
    request.overwriteBinaries = xnote::api::BasesBody::optBool(json, "overwriteBinaries").value_or(false);
    request.base = xnote::api::BasesBody::createRequest(json, parts, withoutSecrets);
    return request;
}

const char* os_name(const xnote::install::TargetOs os)
{
    switch (os) {
        case xnote::install::TargetOs::Linux:   return "linux";
        case xnote::install::TargetOs::Windows: return "windows";
        default:                                return "both";
    }
}

}

/* ------------------------------- routes ------------------------------- */

xnote::server::Response xnote::api::Api::getInstall_(_unused const xnote::server::Request& request) const
{
    if (this->_install.targets == nullptr) throw ErrorException(ExternalCode::ServerNotFound);
    const xnote::install::Payload payload = this->_install.targets->payload();
    std::size_t bases = 0;
    xnote::server::Response response;

    if (this->_catalog != nullptr) {
        for (const xnote::install::BaseEntry& entry: this->_catalog->list()) {
            if (entry.folder.parent_path() == this->_install.folder) bases++;
        }
    }
    response.body = xnote::api::Json::data("{\"appRole\":" + xnote::api::Json::escape(xnote::install::Roles::name(this->_install.role)) + ",\"wizard\":" + flag(this->_install.role == xnote::install::AppRole::Main)
        + ",\"folder\":" + xnote::api::Json::escape(u8(this->_install.folder)) + ",\"portable\":" + flag(this->_install.portable) + ",\"bases\":" + std::to_string(bases)
        + ",\"binaries\":{\"linux\":" + flag(!payload.linuxBinary.empty()) + ",\"windows\":" + flag(!payload.windowsBinary.empty()) + "}}", 0);
    return response;
}

xnote::server::Response xnote::api::Api::getTargets_(_unused const xnote::server::Request& request) const
{
    this->mainOnly_();
    xnote::server::Response response;
    std::string folders = "[";
    std::string drives = "[";

    for (const xnote::install::FolderTarget& one: this->_install.targets->folders()) {
        if (folders.size() > 1) folders += ",";
        folders += "{\"path\":" + xnote::api::Json::escape(u8(one.path)) + ",\"bases\":" + std::to_string(one.bases) + ",\"exists\":" + flag(one.exists) + ",\"writable\":" + flag(one.writable) + "}";
    }
    for (const xnote::install::RemovableDrive& one: this->_install.targets->removable()) {
        if (drives.size() > 1) drives += ",";
        drives += "{\"label\":" + xnote::api::Json::escape(one.label) + ",\"device\":" + xnote::api::Json::escape(one.device) + ",\"path\":" + xnote::api::Json::escape(u8(one.path)) + ",\"fs\":" + xnote::api::Json::escape(one.fs)
            + ",\"freeBytes\":" + std::to_string(one.freeBytes) + ",\"totalBytes\":" + std::to_string(one.totalBytes) + ",\"writable\":" + flag(one.writable) + ",\"bases\":" + std::to_string(one.bases) + "}";
    }
    response.body = xnote::api::Json::data("{\"folders\":" + folders + "],\"removable\":" + drives + "],\"default\":" + xnote::api::Json::escape(u8(this->_install.targets->defaultFolder())) + "}", 0);
    return response;
}

xnote::server::Response xnote::api::Api::checkInstall_(const xnote::server::Request& request) const
{
    this->mainOnly_();
    if (request.body.find("passphrase") != std::string::npos) throw ErrorException(ExternalCode::ApiBadRequest, "a check carries no secret");
    const xnote::api::BasesBodyParts parts = xnote::api::BasesBody::split(request.body);
    const xnote::api::Json json = xnote::api::BasesBody::parse(parts);
    const xnote::install::WizardPlan plan = this->_install.wizard->check(wizard_request(json, parts, true), true);
    xnote::server::Response response;
    std::string warnings = "[";

    for (const xnote::install::WizardWarning& warning: plan.warnings) {
        if (warnings.size() > 1) warnings += ",";
        warnings += "{\"code\":" + xnote::api::Json::escape(warning.code) + ",\"detail\":" + xnote::api::Json::escape(warning.detail) + "}";
    }
    response.body = xnote::api::Json::data("{\"ok\":true,\"target\":" + (plan.target.empty() ? std::string("null") : xnote::api::Json::escape(u8(plan.target))) + ",\"os\":" + xnote::api::Json::escape(os_name(plan.os)) + ",\"warnings\":" + warnings + "]}", 0);
    return response;
}

void xnote::api::Api::publishJob_(const xnote::api::Api::Job& job) const
{
    std::string json;

    {
        std::lock_guard<std::mutex> lock(job.lock);

        json = "{\"id\":" + xnote::api::Json::escape(job.id) + ",\"kind\":\"install\",\"state\":" + xnote::api::Json::escape(job.state) + ",\"progress\":" + std::to_string(job.progress) + ",\"stage\":" + xnote::api::Json::escape(job.stage) + "}";
    }
    this->publish_("job", json);
}

xnote::server::Response xnote::api::Api::runInstall_(const xnote::server::Request& request) const
{
    this->mainOnly_();
    xnote::api::BasesBodyParts parts = xnote::api::BasesBody::split(xnote::api::BasesBody::secretText(request));
    const xnote::api::Json json = xnote::api::BasesBody::parse(parts);
    xnote::install::WizardRequest wizard = wizard_request(json, parts, false);
    std::shared_ptr<xnote::api::Api::Job> job = std::make_shared<xnote::api::Api::Job>();
    const std::shared_ptr<xnote::api::BasesBodyParts> secrets = std::make_shared<xnote::api::BasesBodyParts>(std::move(parts));
    xnote::server::Response response;
    std::lock_guard<std::mutex> lock(this->_jobLock);

    if (this->_job != nullptr) {
        std::lock_guard<std::mutex> state(this->_job->lock);

        if (this->_job->state == "running") throw ErrorException(ExternalCode::InstallBusy);
    }
    (void)this->_install.wizard->check(wizard); // the refusals come back as this answer, not as a failed job
    job->id = new_id();
    this->_job = job; // the previous one (finished) is joined here
    job->thread = std::jthread([this, job, wizard = std::move(wizard), secrets]() mutable {
        xnote::install::WizardResult result;
        std::string error;

        try {
            result = this->_install.wizard->run(wizard, secrets->hasPassphrase ? &secrets->passphrase : nullptr, secrets->hasDuress ? &secrets->duress : nullptr, [this, &job](const std::string& stage, const int progress) {
                {
                    std::lock_guard<std::mutex> state(job->lock);

                    job->stage = stage;
                    job->progress = progress;
                }
                this->publishJob_(*job);
            });
        } catch (...) {
            const xnote::server::Response failed = xnote::api::Errors::fromCurrent();

            error = xnote::api::Json::parse(failed.body).getRaw("error").value_or("{\"code\":\"server.internal\",\"message\":\"Internal error\",\"info\":null}");
        }
        {
            std::lock_guard<std::mutex> state(job->lock);

            if (error.empty()) {
                job->state = "done";
                job->progress = 100;
                job->result = std::move(result);
            } else {
                job->state = "failed";
                job->error = std::move(error);
            }
        }
        this->publishJob_(*job);
    });
    response.status = 202;
    response.body = xnote::api::Json::data("{\"job\":" + xnote::api::Json::escape(job->id) + ",\"kind\":\"install\"}", 0);
    return response;
}

namespace {

std::shared_ptr<xnote::api::Api::Job> find_job(std::mutex& lock, const std::shared_ptr<xnote::api::Api::Job>& job, const std::string& id)
{
    std::lock_guard<std::mutex> guard(lock);

    if (job == nullptr || job->id != id) throw ErrorException(ExternalCode::ServerNotFound);
    return job;
}

}

xnote::server::Response xnote::api::Api::getJob_(const xnote::server::Request& request) const
{
    if (this->_install.wizard == nullptr) throw ErrorException(ExternalCode::ServerNotFound);
    const std::shared_ptr<xnote::api::Api::Job> job = find_job(this->_jobLock, this->_job, request.params.at("j"));
    xnote::server::Response response;
    std::lock_guard<std::mutex> state(job->lock);

    response.body = xnote::api::Json::data("{\"id\":" + xnote::api::Json::escape(job->id) + ",\"kind\":\"install\",\"state\":" + xnote::api::Json::escape(job->state) + ",\"progress\":" + std::to_string(job->progress)
        + ",\"stage\":" + xnote::api::Json::escape(job->stage) + ",\"result\":" + (job->result ? result_json(*job->result) : std::string("null")) + ",\"error\":" + (job->error.empty() ? std::string("null") : job->error) + "}", 0);
    return response;
}

xnote::server::Response xnote::api::Api::launchJob_(const xnote::server::Request& request) const
{
    this->mainOnly_();
    const std::shared_ptr<xnote::api::Api::Job> job = find_job(this->_jobLock, this->_job, request.params.at("j"));
    xnote::install::WizardResult result;
    xnote::server::Response response;

    {
        std::lock_guard<std::mutex> state(job->lock);

        if (job->state != "done" || !job->result) throw ErrorException(ExternalCode::InstallLaunchRefused);
        result = *job->result; // only what the finished job wrote: the client sends no path
    }
    xnote::install::Wizard::launch(result);
    response.status = 202;
    response.body = xnote::api::Json::data("{\"launched\":true}", 0);
    return response;
}

void xnote::api::Api::endJobs(void)
{
    std::shared_ptr<xnote::api::Api::Job> job;

    {
        std::lock_guard<std::mutex> lock(this->_jobLock);

        job = std::move(this->_job);
    }
    job.reset(); // joins the thread of a running wizard
}

xnote::api::Api::~Api()
{
    this->endJobs();
    {
        std::unique_lock<std::shared_mutex> lock(this->_alive->lock); // waits for a listener call in progress

        this->_alive->alive = false; // a store may outlive the Api: its listener does nothing anymore
    }
}
