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
##  End to end tests of the real binary
\**************************************************************/

#define _Manip
#include <utils/utils.hpp>
#include "E2e.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <thread>
#include <chrono>
#include <string>

using tests::e2e::E2eTest;
using tests::e2e::has;

namespace fs = std::filesystem;

namespace {

// base64 of the fake passphrase "fake passphrase one"
const std::string PASS = "ZmFrZSBwYXNzcGhyYXNlIG9uZQ==";

class InstallE2e: public E2eTest {
    protected:
        // The main app: no base next to the binary, no --bases-dir
        void startMain(void)
        {
            ASSERT_NO_FATAL_FAILURE(this->launch({}));
            ASSERT_NO_FATAL_FAILURE(this->login());
        }

        std::string wizardBody(void) const {return "{\"target\":{\"kind\":\"folder\",\"path\":\"" + (this->_dir / "kit").string() + "\"},\"os\":\"linux\",\"mode\":\"profiler\",\"preset\":\"restricted\",\"name\":\"Case example\",\"owner\":\"Ana Example\",\"alias\":\"Otter\",\"passphrase\":\"" + PASS + "\",\"duress\":{\"passphrase\":\"ZmFrZSBkdXJlc3MgcGFzc3BocmFzZQ==\",\"action\":\"decoy\"},\"maxFailures\":4}";};

        // POST /install, then wait for the end of the job; the last answer of GET /jobs/{j}
        std::string runWizard(void)
        {
            const httplib::Result started = this->send("POST", "/api/v1/install", this->wizardBody());

            EXPECT_TRUE(started);
            if (!started) return {};
            EXPECT_EQ(started->status, 202) << started->body;
            const std::size_t at = started->body.find("\"job\":\"");

            if (at == std::string::npos) return {};
            const std::string id = started->body.substr(at + 7, started->body.find('"', at + 7) - at - 7);
            std::string last;

            for (int i = 0; i < 600; i++) {
                const httplib::Result job = this->send("GET", "/api/v1/jobs/" + id);

                if (!job) break;
                last = job->body;
                if (last.find("\"state\":\"running\"") == std::string::npos) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            return last;
        }
};

} // namespace

TEST_F(InstallE2e, TheMainAppWizardWritesARestrictedBaseThenTheCopyIsALauncherThatUnlocksIt) {
    ASSERT_NO_FATAL_FAILURE(this->startMain());
    EXPECT_TRUE(has(this->send("GET", "/api/v1/session"), "\"appRole\":\"main\""));
    EXPECT_TRUE(has(this->send("GET", "/api/v1/session"), "\"window\":{\"kind\":\"none\"")); // --no-window: the address is printed
    EXPECT_TRUE(has(this->send("GET", "/api/v1/install"), "\"wizard\":true"));
    // the main app itself creates Open bases only
    const httplib::Result refused = this->send("POST", "/api/v1/bases", "{\"mode\":\"profiler\",\"preset\":\"restricted\",\"name\":\"x\",\"passphrase\":\"" + PASS + "\"}");

    ASSERT_TRUE(refused);
    EXPECT_EQ(refused->status, 403);

    const std::string done = this->runWizard();

    ASSERT_NE(done.find("\"state\":\"done\""), std::string::npos) << done;
    EXPECT_TRUE(fs::is_regular_file(this->_dir / "kit" / "xnote"));
    EXPECT_TRUE(fs::is_directory(this->_dir / "kit" / "bases"));
    EXPECT_FALSE(has(this->send("GET", "/api/v1/bases"), "Otter")); // nothing stays open or listed in the main app
    (void)this->_process.stop();

    // The copy: a base next to the binary, so it is a launcher; the passphrase unlocks the base and the settings
    ASSERT_NO_FATAL_FAILURE(this->launch({}, (this->_dir / "kit" / "xnote").string()));
    ASSERT_NO_FATAL_FAILURE(this->login());
    EXPECT_TRUE(has(this->send("GET", "/api/v1/session"), "\"appRole\":\"launcher\""));
    const httplib::Result list = this->send("GET", "/api/v1/bases");

    ASSERT_TRUE(list);
    EXPECT_NE(list->body.find("\"alias\":\"Otter\""), std::string::npos) << list->body;
    EXPECT_NE(list->body.find("\"locked\":true"), std::string::npos);
    const std::size_t at = list->body.find("\"id\":\"b-");

    ASSERT_NE(at, std::string::npos);
    const std::string id = list->body.substr(at + 6, 14);

    EXPECT_TRUE(has(this->send("GET", "/api/v1/bases/" + id + "/settings"), "\"lockReason\":\"base_locked\""));
    const httplib::Result unlocked = this->send("POST", "/api/v1/bases/" + id + "/unlock", "{\"passphrase\":\"" + PASS + "\"}");

    ASSERT_TRUE(unlocked);
    EXPECT_EQ(unlocked->status, 200) << unlocked->body;
    const httplib::Result settings = this->send("GET", "/api/v1/bases/" + id + "/settings");

    ASSERT_TRUE(settings);
    EXPECT_NE(settings->body.find("\"maxFailures\":4"), std::string::npos) << settings->body;
    EXPECT_NE(settings->body.find("\"editable\":true"), std::string::npos);
    EXPECT_TRUE(has(this->send("PUT", "/api/v1/bases/" + id + "/settings", "{\"alias\":\"Badger\",\"maxFailures\":7}"), "\"alias\":\"Badger\""));
    EXPECT_TRUE(has(this->send("GET", "/api/v1/bases"), "\"alias\":\"Badger\""));
    const httplib::Result locked = this->send("POST", "/api/v1/bases/" + id + "/lock");

    ASSERT_TRUE(locked);
    EXPECT_EQ(locked->status, 200) << locked->body;
    EXPECT_TRUE(has(this->send("GET", "/api/v1/bases/" + id + "/settings"), "\"lockReason\":\"base_locked\"")); // locked again, the new name kept
    EXPECT_TRUE(has(this->send("GET", "/api/v1/bases"), "\"alias\":\"Badger\""));
}

TEST_F(InstallE2e, TheMainAppCannotChangeTheSettingsOfABaseItFound) {
    ASSERT_NO_FATAL_FAILURE(this->startMain());
    ASSERT_NE(this->runWizard().find("\"state\":\"done\""), std::string::npos);
    const httplib::Result scan = this->send("POST", "/api/v1/bases/scan", "{\"path\":\"" + (this->_dir / "kit").string() + "\"}");

    ASSERT_TRUE(scan);
    EXPECT_EQ(scan->status, 200);
    EXPECT_NE(scan->body.find("\"refused\":true"), std::string::npos) << scan->body; // encrypted: found, never opened
    const std::size_t at = scan->body.find("\"id\":\"b-");

    ASSERT_NE(at, std::string::npos);
    const std::string id = scan->body.substr(at + 6, 14);
    const httplib::Result put = this->send("PUT", "/api/v1/bases/" + id + "/settings", "{\"alias\":\"Badger\"}");

    ASSERT_TRUE(put);
    EXPECT_EQ(put->status, 403);
    EXPECT_NE(put->body.find("install.settings_locked"), std::string::npos);
    EXPECT_EQ(this->send("POST", "/api/v1/bases/" + id + "/unlock", "{\"passphrase\":\"" + PASS + "\"}")->status, 403);
}
