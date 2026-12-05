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
##  Unit tests
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Targets.hpp"
#include "xnote/install/wizard/Wizard.hpp"
#include "xnote/install/wizard/Roles.hpp"
#include "xnote/install/BaseCatalog.hpp"
#include "xnote/install/FakeOpener.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/server/Router.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/api/Api.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <utility>
#include <thread>
#include <chrono>
#include <memory>
#include <string>
#include <vector>
#include <mutex>
#include <tuple>

using xnote::install::AppRole;
using xnote::server::Method;

namespace fs = std::filesystem;

/* ------------------------------- fixture ------------------------------- */

namespace {

// base64 of fake passphrases: "fake passphrase one" / "fake duress passphrase"
const std::string PASS = "ZmFrZSBwYXNzcGhyYXNlIG9uZQ==";
const std::string DURESS = "ZmFrZSBkdXJlc3MgcGFzc3BocmFzZQ==";

class InstallTest: public ::testing::Test {
    protected:
        tests::install::TempDir _root;
        tests::install::FakeOpener _opener;
        xnote::server::Router _router;
        std::unique_ptr<xnote::api::Api> _api;
        std::unique_ptr<xnote::install::BaseCatalog> _catalog;
        std::unique_ptr<xnote::install::Targets> _targets;
        std::unique_ptr<xnote::install::Wizard> _wizard;
        std::vector<std::pair<std::string, std::string>> _events;
        std::mutex _eventLock;

        void put(const fs::path& path, const std::string& text, const bool executable = false)
        {
            fs::create_directories(path.parent_path());
            std::ofstream(path, std::ios::binary) << text;
            if (executable) fs::permissions(path, fs::perms::owner_all);
        }

        void start(const AppRole role, const bool context = true)
        {
            xnote::install::TargetsConfig config;
            xnote::api::InstallContext install;
            xnote::api::SessionInfo session;

            this->_root.make("program");
            this->put(this->_root.sub("program/xnote"), "#!/bin/sh\ntouch launched.marker\n");
            this->put(this->_root.sub("program/payload/xnote.exe"), "fake windows binary");
            config.program = this->_root.sub("program");
            config.home = this->_root.make("home");
            config.data = this->_root.sub("data");
            config.mountinfo = this->_root.sub("no-mountinfo");
            this->_targets = std::make_unique<xnote::install::Targets>(this->_opener, config);
            this->_wizard = std::make_unique<xnote::install::Wizard>(this->_opener, *this->_targets);
            this->_catalog = std::make_unique<xnote::install::BaseCatalog>(this->_opener, std::vector<fs::path>{this->_root.sub("bases")}, role == AppRole::Main);
            this->_api = std::make_unique<xnote::api::Api>();
            session.appRole = std::string(xnote::install::Roles::name(role));
            this->_api->setSession(session);
            this->_api->setPublisher([this](const std::string_view type, const std::string_view json) {
                std::lock_guard<std::mutex> lock(this->_eventLock);

                this->_events.emplace_back(std::string(type), std::string(json));
            });
            this->_api->setCatalog(*this->_catalog);
            install.wizard = this->_wizard.get();
            install.targets = this->_targets.get();
            install.role = role;
            install.folder = this->_root.sub("bases");
            if (context) this->_api->setInstall(install);
            this->_api->install(this->_router);
        }

        xnote::server::Response call(const Method method, const std::string& target, const std::string& body = "")
        {
            xnote::server::Request request;

            request.method = method;
            request.path = target;
            if (method == Method::Post && (target == "/api/v1/bases" || target == "/api/v1/install" || target.ends_with("/unlock"))) { // the server streams these bodies into a SecureBuffer
                request.secret = std::make_shared<xnote::crypto::SecureBuffer>(xnote::crypto::SecureBuffer::from({reinterpret_cast<const std::uint8_t*>(body.data()), body.size()}));
            } else request.body = body;
            return this->_router.dispatch(request);
        }

        std::string target(const std::string& sub = "install") const    {return "\"" + this->_root.sub(sub).generic_string() + "\"";};
        std::string openBody(const std::string& extra = "") const       {return "{\"target\":{\"kind\":\"folder\",\"path\":" + this->target() + "},\"mode\":\"notebook\",\"preset\":\"open\",\"name\":\"Trip notes\"" + extra + "}";};
        std::string restrictedBody(const std::string& extra = "") const {return "{\"target\":{\"path\":" + this->target() + "},\"mode\":\"vault\",\"preset\":\"restricted\",\"name\":\"Accounts\",\"passphrase\":\"" + PASS + "\"" + extra + "}";};

        // POST /install, then wait for the job to end; the last GET /jobs/{j} answer
        xnote::server::Response install(const std::string& body, std::string& id)
        {
            const xnote::server::Response started = this->call(Method::Post, "/api/v1/install", body);
            const std::size_t at = started.body.find("\"job\":\"");

            if (started.status != 202 || at == std::string::npos) return started;
            id = started.body.substr(at + 7, started.body.find('"', at + 7) - at - 7);
            xnote::server::Response last;

            for (int i = 0; i < 500; i++) {
                last = this->call(Method::Get, "/api/v1/jobs/" + id);
                if (last.body.find("\"state\":\"running\"") == std::string::npos) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            return last;
        }
};

bool has(const xnote::server::Response& response, const std::string& text)
{
    return response.body.find(text) != std::string::npos;
}

} // namespace

/* ------------------------------- session, state ------------------------------- */

TEST_F(InstallTest, TheSessionCarriesTheAppRole) {
    this->start(AppRole::Main);
    EXPECT_TRUE(has(this->call(Method::Get, "/api/v1/session"), R"("appRole":"main")"));
}

TEST_F(InstallTest, InstallStateOfTheMainApp) {
    this->start(AppRole::Main);
    const xnote::server::Response response = this->call(Method::Get, "/api/v1/install");

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, R"("appRole":"main")"));
    EXPECT_TRUE(has(response, R"("wizard":true)"));
    EXPECT_TRUE(has(response, R"("portable":false)"));
    EXPECT_TRUE(has(response, R"("binaries":{"linux":true,"windows":true})"));
}

TEST_F(InstallTest, InstallStateOfALauncherIsThereButNoWizard) {
    this->start(AppRole::Launcher);
    const xnote::server::Response response = this->call(Method::Get, "/api/v1/install");

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, R"("wizard":false)"));
}

TEST_F(InstallTest, WithoutAnInstallContextTheRoutesAreNotFound) {
    this->start(AppRole::Main, false);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/install").status, 404);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/install/targets").status, 404);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/install", this->openBody()).status, 404);
}

TEST_F(InstallTest, TargetsListFoldersAndDrivesInTheMainAppOnly) {
    this->start(AppRole::Main);
    const xnote::server::Response response = this->call(Method::Get, "/api/v1/install/targets");

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, R"("folders":[)"));
    EXPECT_TRUE(has(response, R"("removable":[])"));
    EXPECT_TRUE(has(response, R"("default":)"));
    EXPECT_TRUE(has(response, R"("writable":true)"));
}

TEST_F(InstallTest, EveryWizardRouteIsRefusedOutsideTheMainApp) {
    this->start(AppRole::Launcher);
    for (const auto& [method, path, body]: std::vector<std::tuple<Method, std::string, std::string>>{
        {Method::Get, "/api/v1/install/targets", ""}, {Method::Post, "/api/v1/install/check", this->openBody()}, {Method::Post, "/api/v1/install", this->openBody()},
        {Method::Post, "/api/v1/bases/scan", "{}"}}) {
        const xnote::server::Response response = this->call(method, path, body);

        EXPECT_EQ(response.status, 403) << path;
        EXPECT_TRUE(has(response, "install.role_refused")) << path;
    }
    EXPECT_FALSE(fs::exists(this->_root.sub("install")));
}

/* ------------------------------- check ------------------------------- */

TEST_F(InstallTest, ACheckAnswersTheTargetAndTheWarningsAndWritesNothing) {
    this->start(AppRole::Main);
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/install/check", this->openBody());

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, R"("ok":true)"));
    EXPECT_TRUE(has(response, R"("os":"both")"));
    EXPECT_TRUE(has(response, R"("warnings":[])"));
    EXPECT_FALSE(fs::exists(this->_root.sub("install")));
}

TEST_F(InstallTest, ACheckOfAnEncryptedBaseNeedsNoPassphraseAndRefusesOne) {
    this->start(AppRole::Main);
    const std::string body = "{\"target\":{\"path\":" + this->target() + "},\"mode\":\"vault\",\"preset\":\"restricted\",\"name\":\"Accounts\",\"duress\":{\"action\":\"decoy\"}}";

    EXPECT_EQ(this->call(Method::Post, "/api/v1/install/check", body).status, 200);
    const xnote::server::Response leaked = this->call(Method::Post, "/api/v1/install/check", this->restrictedBody());

    EXPECT_EQ(leaked.status, 400); // a check carries no secret
    EXPECT_FALSE(has(leaked, PASS));
}

TEST_F(InstallTest, ACheckRefusesABadTargetALevelAndAMissingBinary) {
    this->start(AppRole::Main);
    EXPECT_TRUE(has(this->call(Method::Post, "/api/v1/install/check", R"({"target":{"path":"relative"},"mode":"notebook","preset":"open","name":"x"})"), "install.invalid_target"));
    EXPECT_TRUE(has(this->call(Method::Post, "/api/v1/install/check", R"({"target":{"path":"/tmp/x"},"mode":"notebook","preset":"restricted","name":"x"})"), "install.invalid_level"));
    EXPECT_EQ(this->call(Method::Post, "/api/v1/install", R"({"mode":"notebook","preset":"open","name":"x"})").status, 400); // a run needs its target
    fs::remove(this->_root.sub("program/payload/xnote.exe"));
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/install/check", this->openBody(R"(,"os":"windows")"));

    EXPECT_EQ(response.status, 409);
    EXPECT_TRUE(has(response, "install.binary_missing"));
    EXPECT_EQ(this->call(Method::Post, "/api/v1/install/check", this->openBody(R"(,"os":"mac")")).status, 400);
}

TEST_F(InstallTest, ACheckMayBePartialAndOnlyChecksWhatIsSent) {
    this->start(AppRole::Main);
    const xnote::server::Response nothing = this->call(Method::Post, "/api/v1/install/check", "{}");

    EXPECT_EQ(nothing.status, 200);
    EXPECT_TRUE(has(nothing, R"("target":null)"));
    const xnote::server::Response target = this->call(Method::Post, "/api/v1/install/check", "{\"target\":{\"path\":" + this->target() + "},\"os\":\"linux\",\"name\":\"xnote\"}"); // the target step of the web

    EXPECT_EQ(target.status, 200);
    EXPECT_TRUE(has(target, R"("os":"linux")"));
    EXPECT_FALSE(fs::exists(this->_root.sub("install")));
    EXPECT_EQ(this->call(Method::Post, "/api/v1/install/check", R"({"target":{"path":"relative"}})").status, 400); // what is sent must be valid
    EXPECT_EQ(this->call(Method::Post, "/api/v1/install/check", R"({"os":"mac"})").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/install/check", R"({"mode":"notebook","preset":"restricted","name":"x"})").status, 400); // mode and preset together: checked
    fs::remove(this->_root.sub("program/payload/xnote.exe"));
    EXPECT_EQ(this->call(Method::Post, "/api/v1/install/check", R"({"os":"windows"})").status, 409);
}

/* ------------------------------- run ------------------------------- */

TEST_F(InstallTest, TheWizardRunsAsAJobAndEndsWithItsResult) {
    this->start(AppRole::Main);
    std::string id;
    const xnote::server::Response done = this->install(this->restrictedBody(R"(,"duress":{"passphrase":")" + DURESS + R"(","action":"decoy"},"maxFailures":4)"), id);

    ASSERT_FALSE(id.empty());
    EXPECT_EQ(done.status, 200);
    EXPECT_TRUE(has(done, R"("state":"done")"));
    EXPECT_TRUE(has(done, R"("progress":100)"));
    EXPECT_TRUE(has(done, R"("kind":"install")"));
    EXPECT_TRUE(has(done, R"("level":3)"));
    EXPECT_TRUE(has(done, R"("folder":"bases/b-)"));
    EXPECT_TRUE(has(done, R"("launch":")"));
    EXPECT_TRUE(has(done, R"("error":null)"));
    EXPECT_FALSE(has(done, "fake passphrase")); // no secret in an answer
    EXPECT_TRUE(fs::exists(this->_root.sub("install/xnote")));
    EXPECT_TRUE(fs::exists(this->_root.sub("install/xnote.exe")));
    EXPECT_EQ(this->_opener.bases.begin()->second.duress, "fake duress passphrase");
    EXPECT_EQ(this->_opener.bases.begin()->second.maxFailures, 4);
    EXPECT_EQ(this->_opener.locks.load(), 1);
}

TEST_F(InstallTest, EachStageIsAnEventOfTheStreamAndTheLastOneIsDone) {
    this->start(AppRole::Main);
    std::string id;

    (void)this->install(this->openBody(), id);
    std::lock_guard<std::mutex> lock(this->_eventLock);
    std::vector<std::string> jobs;

    for (const auto& [type, json]: this->_events) {
        if (type == "job") jobs.push_back(json);
    }
    ASSERT_GE(jobs.size(), 4u);
    EXPECT_NE(jobs.front().find("\"stage\":\"folder\""), std::string::npos);
    EXPECT_NE(jobs.front().find("\"state\":\"running\""), std::string::npos);
    EXPECT_NE(jobs.back().find("\"state\":\"done\""), std::string::npos);
    EXPECT_NE(jobs.back().find(id), std::string::npos);
}

TEST_F(InstallTest, ARefusedInstallIsAnAnswerNotAJob) {
    this->start(AppRole::Main);
    std::string id;
    const xnote::server::Response response = this->install(R"({"target":{"path":"relative"},"mode":"notebook","preset":"open","name":"x"})", id);

    EXPECT_EQ(response.status, 400);
    EXPECT_TRUE(id.empty());
    EXPECT_EQ(this->call(Method::Get, "/api/v1/jobs/j-none").status, 404);
}

TEST_F(InstallTest, AFailedJobCarriesTheErrorAndLeavesNothing) {
    this->start(AppRole::Main);
    this->_opener.failCreate = true;
    std::string id;
    const xnote::server::Response done = this->install(this->openBody(), id);

    EXPECT_TRUE(has(done, R"("state":"failed")"));
    EXPECT_TRUE(has(done, R"("code":"storage.io")"));
    EXPECT_TRUE(has(done, R"("result":null)"));
    EXPECT_FALSE(fs::exists(this->_root.sub("install")));
}

TEST_F(InstallTest, AnotherInstallCanFollowAFinishedOne) {
    this->start(AppRole::Main);
    std::string first;
    std::string second;

    (void)this->install(this->openBody(), first);
    (void)this->install(this->openBody(), second);
    EXPECT_NE(first, second);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/jobs/" + first).status, 404); // only the last job is kept
    EXPECT_EQ(this->call(Method::Get, "/api/v1/jobs/" + second).status, 200);
}

/* ------------------------------- launch ------------------------------- */

#ifndef _WIN32
    TEST_F(InstallTest, LaunchStartsTheCopyTheFinishedJobWrote) {
        this->start(AppRole::Main);
        std::string id;

        (void)this->install(this->openBody(), id);
        const xnote::server::Response response = this->call(Method::Post, "/api/v1/jobs/" + id + "/launch", "{\"path\":\"/bin/true\"}"); // a path from the client is never read

        EXPECT_EQ(response.status, 202);
        EXPECT_TRUE(has(response, R"("launched":true)"));
        for (int i = 0; i < 100 && !fs::exists(this->_root.sub("install/launched.marker")); i++)
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        EXPECT_TRUE(fs::exists(this->_root.sub("install/launched.marker")));
    }

    TEST_F(InstallTest, LaunchIsRefusedWhenTheBinaryIsGone) {
        this->start(AppRole::Main);
        std::string id;

        (void)this->install(this->openBody(), id);
        fs::remove(this->_root.sub("install/xnote"));
        const xnote::server::Response response = this->call(Method::Post, "/api/v1/jobs/" + id + "/launch");

        EXPECT_EQ(response.status, 409);
        EXPECT_TRUE(has(response, "install.launch_refused"));
    }
#endif

TEST_F(InstallTest, LaunchIsRefusedForAJobThatFailedAndForAnUnknownOne) {
    this->start(AppRole::Main);
    this->_opener.failCreate = true;
    std::string id;

    (void)this->install(this->openBody(), id);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/jobs/" + id + "/launch").status, 409);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/jobs/j-none/launch").status, 404);
}

/* ------------------------------- scan ------------------------------- */

TEST_F(InstallTest, ScanListsTheBasesOfAFolderAndRefusesTheEncryptedOnes) {
    this->_opener.add(this->_root, "found/trip", "notebook", 0, "Trip");
    this->_opener.add(this->_root, "found/b-cccccccccccc", "vault", 3, "Fox", "fake passphrase three");
    this->start(AppRole::Main);
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/bases/scan", "{\"path\":" + this->target("found") + "}");

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, R"("alias":"Fox")"));
    EXPECT_TRUE(has(response, R"("alias":"Trip")"));
    EXPECT_TRUE(has(response, R"("refused":true)"));
    EXPECT_TRUE(has(response, R"("folder":")"));
    EXPECT_FALSE(has(response, "fake passphrase"));
    const std::size_t at = response.body.find("\"id\":\"b-cccccccccccc\"");

    EXPECT_NE(at, std::string::npos);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/b-cccccccccccc/unlock", "{\"passphrase\":\"" + PASS + "\"}").status, 403);
    EXPECT_EQ(this->_opener.unlocks.load(), 0);
}

TEST_F(InstallTest, ScanOfAnInstallFolderLooksInItsBasesFolder) {
    this->_opener.add(this->_root, "kit/bases/trip", "notebook", 0, "Trip");
    this->start(AppRole::Main);
    EXPECT_TRUE(has(this->call(Method::Post, "/api/v1/bases/scan", "{\"path\":" + this->target("kit") + "}"), R"("alias":"Trip")"));
}

TEST_F(InstallTest, ScanRefusesARelativeOrMissingPathAndAnEmptyBodyScansTheUsualPlaces) {
    this->start(AppRole::Main);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/scan", R"({"path":"relative"})").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/scan", "{\"path\":" + this->target("missing") + "}").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/scan", "[]").status, 400);
    const xnote::server::Response usual = this->call(Method::Post, "/api/v1/bases/scan");

    EXPECT_EQ(usual.status, 200);
    EXPECT_TRUE(has(usual, R"("data":[])"));
}

/* ------------------------------- settings ------------------------------- */

namespace {

class SettingsTest: public InstallTest {
    protected:
        void begin(const AppRole role)
        {
            tests::install::FakeOpener::Fake& fake = this->_opener.add(this->_root, "bases/b-aaaaaaaaaaaa", "vault", 3, "Otter", "fake passphrase one");

            fake.entry.maxFailures = 5;
            this->_opener.add(this->_root, "bases/b-bbbbbbbbbbbb", "vault", 3, "Heron", "fake passphrase two");
            this->_opener.add(this->_root, "bases/notes", "notebook", 0, "Notes");
            this->start(role);
        }

        std::string settings(const std::string& id = "b-aaaaaaaaaaaa") {return "/api/v1/bases/" + id + "/settings";};
};

} // namespace

TEST_F(SettingsTest, ALockedBaseShowsItsClearSettingsReadOnly) {
    this->begin(AppRole::Launcher);
    const xnote::server::Response response = this->call(Method::Get, this->settings());

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, R"("alias":"Otter","displayName":null,"maxFailures":5,"editable":false,"lockReason":"base_locked")"));
}

TEST_F(SettingsTest, UnlockingTheBaseUnlocksItsSettings) {
    this->begin(AppRole::Launcher);
    ASSERT_EQ(this->call(Method::Post, "/api/v1/bases/b-aaaaaaaaaaaa/unlock", "{\"passphrase\":\"" + PASS + "\"}").status, 200);
    EXPECT_TRUE(has(this->call(Method::Get, this->settings()), R"("editable":true,"lockReason":null)"));
    const xnote::server::Response put = this->call(Method::Put, this->settings(), R"({"alias":"Badger","displayName":"Work","displayNameAck":true,"maxFailures":9})");

    EXPECT_EQ(put.status, 200);
    EXPECT_TRUE(has(put, R"("alias":"Badger","displayName":"Work","maxFailures":9,"editable":true)"));
    EXPECT_TRUE(has(this->call(Method::Get, "/api/v1/bases"), R"("alias":"Badger")"));
}

TEST_F(SettingsTest, APartialUpdateKeepsTheRestAndNullRemovesTheDisplayName) {
    this->begin(AppRole::Launcher);
    ASSERT_EQ(this->call(Method::Post, "/api/v1/bases/b-aaaaaaaaaaaa/unlock", "{\"passphrase\":\"" + PASS + "\"}").status, 200);
    (void)this->call(Method::Put, this->settings(), R"({"displayName":"Work","displayNameAck":true})");
    const xnote::server::Response put = this->call(Method::Put, this->settings(), R"({"maxFailures":0})");

    EXPECT_TRUE(has(put, R"("alias":"Otter","displayName":"Work","maxFailures":0)"));
    EXPECT_TRUE(has(this->call(Method::Put, this->settings(), R"({"displayName":null})"), R"("displayName":null)"));
}

TEST_F(SettingsTest, TheRulesOfCreationApplyToARename) {
    this->begin(AppRole::Launcher);
    ASSERT_EQ(this->call(Method::Post, "/api/v1/bases/b-aaaaaaaaaaaa/unlock", "{\"passphrase\":\"" + PASS + "\"}").status, 200);
    EXPECT_TRUE(has(this->call(Method::Put, this->settings(), R"({"alias":"bad/alias"})"), "install.invalid_alias"));
    EXPECT_TRUE(has(this->call(Method::Put, this->settings(), R"({"displayName":"Work"})"), "install.invalid_alias")); // no acknowledgement
    EXPECT_TRUE(has(this->call(Method::Put, this->settings(), R"({"alias":"Heron"})"), "install.alias_taken"));
    EXPECT_EQ(this->call(Method::Put, this->settings(), R"({"alias":"Heron"})").status, 409);
    EXPECT_TRUE(has(this->call(Method::Put, this->settings(), R"({"maxFailures":51})"), "storage.invalid_spec"));
    EXPECT_EQ(this->call(Method::Put, this->settings(), R"({"maxFailures":5000})").status, 400);
    EXPECT_EQ(this->call(Method::Put, this->settings(), R"({"maxFailures":"3"})").status, 400);
    EXPECT_EQ(this->call(Method::Put, this->settings(), "{}").status, 400);
    EXPECT_EQ(this->call(Method::Put, this->settings(), R"({"passphrase":"x","alias":"A"})").status, 400);
    EXPECT_EQ(this->_opener.listings.load(), 0);
}

TEST_F(SettingsTest, ALockedBaseRefusesTheChange) {
    this->begin(AppRole::Launcher);
    const xnote::server::Response put = this->call(Method::Put, this->settings(), R"({"alias":"Badger"})");

    EXPECT_EQ(put.status, 423);
    EXPECT_TRUE(has(put, "api.base_locked"));
}

TEST_F(SettingsTest, TheMainAppRoleNeverChangesTheSettings) {
    this->begin(AppRole::Main);
    EXPECT_TRUE(has(this->call(Method::Get, this->settings()), R"("editable":false,"lockReason":"main_role")"));
    const xnote::server::Response put = this->call(Method::Put, this->settings(), R"({"alias":"Badger"})");

    EXPECT_EQ(put.status, 403);
    EXPECT_TRUE(has(put, "install.settings_locked"));
    EXPECT_EQ(this->_opener.listings.load(), 0);
}

TEST_F(SettingsTest, AnOpenBaseHasNoSettingsToChange) {
    this->begin(AppRole::Launcher);
    EXPECT_TRUE(has(this->call(Method::Get, this->settings("notes")), R"("displayName":null,"maxFailures":null,"editable":false,"lockReason":"not_sealed")"));
    ASSERT_EQ(this->call(Method::Post, "/api/v1/bases/notes/open").status, 200);
    const xnote::server::Response put = this->call(Method::Put, this->settings("notes"), R"({"alias":"Badger"})");

    EXPECT_EQ(put.status, 409);
    EXPECT_TRUE(has(put, "install.not_sealed"));
}

TEST_F(SettingsTest, AReadOnlyOpenIsReadOnlyHere) {
    this->begin(AppRole::Launcher);
    ASSERT_EQ(this->call(Method::Post, "/api/v1/bases/b-aaaaaaaaaaaa/unlock", "{\"passphrase\":\"" + PASS + "\",\"readOnly\":true}").status, 200);
    EXPECT_TRUE(has(this->call(Method::Get, this->settings()), R"("lockReason":"read_only")"));
    EXPECT_EQ(this->call(Method::Put, this->settings(), R"({"alias":"Badger"})").status, 403);
}

TEST_F(SettingsTest, AnUnknownBaseIsNotFound) {
    this->begin(AppRole::Launcher);
    EXPECT_EQ(this->call(Method::Get, this->settings("nope")).status, 404);
    EXPECT_EQ(this->call(Method::Put, this->settings("nope"), R"({"alias":"Badger"})").status, 404);
}
