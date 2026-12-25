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
##  @file Bases.cpp

File Description:
##  End to end tests of the bases on the real binary: create, lock, unlock, wrong passphrase, self-destruct, duress, panic, heartbeat
\**************************************************************/

#define _Manip
#include <utils/utils.hpp>
#include "E2e.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <string>

using tests::e2e::E2eTest;
using tests::e2e::Listener;
using tests::e2e::has;

namespace {

// base64 of a fake passphrase (the wire carries the passphrases as base64)
std::string b64(const std::string& text)
{
    return utils::smanip::codec::Base64Codec().encode(text);
}

const std::string PASS = "fake passphrase one";
const std::string WRONG = "fake wrong passphrase";
const std::string DURESS = "fake duress passphrase";

class BasesE2e: public E2eTest {
    protected:
        std::filesystem::path _bases; // the install folder of the run

        void start(const std::vector<std::string>& more = {})
        {
            std::vector<std::string> arguments = {"--bases-dir", (this->_dir / "bases").string()};

            this->_bases = this->_dir / "bases";
            arguments.insert(arguments.end(), more.begin(), more.end());
            ASSERT_NO_FATAL_FAILURE(this->launch(arguments));
            ASSERT_NO_FATAL_FAILURE(this->login());
        }

        // POST /bases of a restricted profiler base; the id of the new base
        std::string createRestricted(const std::string& extra = "")
        {
            const httplib::Result created = this->send("POST", "/api/v1/bases", R"({"mode":"profiler","preset":"restricted","name":"Case example","owner":"Ana Example","alias":"Otter","passphrase":")" + b64(PASS) + "\"" + extra + "}");

            EXPECT_TRUE(created);
            if (!created) return {};
            EXPECT_EQ(created->status, 201) << created->body;
            const std::size_t at = created->body.find("\"id\":\"b-");

            return at == std::string::npos ? std::string() : created->body.substr(at + 6, 14);
        }

        httplib::Result unlock(const std::string& id, const std::string& passphrase, const bool readOnly = false) {return this->send("POST", "/api/v1/bases/" + id + "/unlock", "{\"passphrase\":\"" + b64(passphrase) + "\",\"readOnly\":" + (readOnly ? "true" : "false") + "}");};

        httplib::Result putEntity(const std::string& id, const std::string& entity) {return this->send("POST", "/api/v1/b/" + id + "/entities", "{\"author\":\"Ana Example\",\"id\":\"" + entity + "\",\"data\":{\"type\":\"person\",\"name\":\"fake entity\"}}");};
};

} // namespace

/* ------------------------------- create, lock, unlock ------------------------------- */

TEST_F(BasesE2e, ARestrictedBaseIsCreatedLockedAndUnlockedWithItsData) {
    ASSERT_NO_FATAL_FAILURE(this->start());
    EXPECT_TRUE(has(this->send("GET", "/api/v1/bases"), "\"data\":[]"));
    Listener events(this->_port, this->headers());

    ASSERT_TRUE(events.waitFor(": ready"));
    const std::string id = this->createRestricted();

    ASSERT_EQ(id.size(), 14u);
    EXPECT_TRUE(std::filesystem::exists(this->_bases / id / "base.xnote"));

    const httplib::Result written = this->putEntity(id, "e2e-entity");

    ASSERT_TRUE(written);
    EXPECT_EQ(written->status, 201) << written->body;

    // Lock: the page clears its site data, every stream hears it, the routes of the base answer 423 and the listing hides the real name
    const httplib::Result locked = this->send("POST", "/api/v1/bases/" + id + "/lock", "{}");

    ASSERT_TRUE(locked);
    EXPECT_EQ(locked->status, 200) << locked->body;
    EXPECT_NE(locked->get_header_value("Clear-Site-Data").find("storage"), std::string::npos);
    EXPECT_TRUE(has(locked, "\"locked\":true"));
    EXPECT_TRUE(events.waitFor("event: lock"));
    EXPECT_TRUE(events.waitFor("\"base\":\"" + id + "\""));
    const httplib::Result closed = this->send("GET", "/api/v1/b/" + id + "/entities");

    ASSERT_TRUE(closed);
    EXPECT_EQ(closed->status, 423);
    const httplib::Result listing = this->send("GET", "/api/v1/bases");

    ASSERT_TRUE(listing);
    EXPECT_TRUE(has(listing, "\"alias\":\"Otter\""));
    EXPECT_FALSE(has(listing, "Case example"));
    EXPECT_FALSE(has(listing, "Ana Example"));

    // Unlock again: the page written before the lock is read back
    const httplib::Result unlocked = this->unlock(id, PASS);

    ASSERT_TRUE(unlocked);
    ASSERT_EQ(unlocked->status, 200) << unlocked->body;
    EXPECT_TRUE(has(unlocked, "Case example"));
    const httplib::Result read = this->send("GET", "/api/v1/b/" + id + "/entities/e2e-entity");

    ASSERT_TRUE(read);
    EXPECT_EQ(read->status, 200);
    EXPECT_TRUE(has(read, "fake entity"));
    EXPECT_EQ(this->unlock(id, PASS)->status, 409); // already unlocked
}

TEST_F(BasesE2e, ACreatedBaseIsListedLockedAtTheNextLaunchAndUnlocks) {
    ASSERT_NO_FATAL_FAILURE(this->start());
    const std::string id = this->createRestricted();

    ASSERT_EQ(id.size(), 14u);
    (void)this->_process.stop(); // SIGTERM with a sensitive base unlocked is a wipe (no final save): the save of the creation is what stays
    ASSERT_NO_FATAL_FAILURE(this->start());
    const httplib::Result listing = this->send("GET", "/api/v1/bases");

    ASSERT_TRUE(listing);
    EXPECT_TRUE(has(listing, "\"id\":\"" + id + "\""));
    EXPECT_TRUE(has(listing, "\"locked\":true"));
    const httplib::Result unlocked = this->unlock(id, PASS);

    ASSERT_TRUE(unlocked);
    EXPECT_EQ(unlocked->status, 200) << unlocked->body;
}

/* ------------------------------- wrong passphrase, self-destruct ------------------------------- */

TEST_F(BasesE2e, AWrongPassphraseCountsDownThenTheBaseDestroysItself) {
    ASSERT_NO_FATAL_FAILURE(this->start());
    const std::string id = this->createRestricted(R"(,"maxFailures":3)");

    ASSERT_EQ(id.size(), 14u);
    ASSERT_EQ(this->send("POST", "/api/v1/bases/" + id + "/lock", "{}")->status, 200);

    const httplib::Result first = this->unlock(id, WRONG);

    ASSERT_TRUE(first);
    EXPECT_EQ(first->status, 403);
    EXPECT_TRUE(has(first, "install.wrong_passphrase"));
    EXPECT_TRUE(has(first, "\"remaining\":2"));
    EXPECT_TRUE(has(this->unlock(id, WRONG), "\"remaining\":1"));

    const httplib::Result last = this->unlock(id, WRONG); // the limit: 410 on that same attempt

    ASSERT_TRUE(last);
    EXPECT_EQ(last->status, 410);
    EXPECT_TRUE(has(last, "install.base_destroyed"));
    EXPECT_FALSE(std::filesystem::exists(this->_bases / id));
    EXPECT_EQ(this->unlock(id, PASS)->status, 410); // even the right passphrase: it is gone
    EXPECT_FALSE(has(this->send("GET", "/api/v1/bases"), id));
}

/* ------------------------------- duress ------------------------------- */

TEST_F(BasesE2e, TheDuressPassphraseOpensADecoyThatLooksLikeAnyUnlock) {
    ASSERT_NO_FATAL_FAILURE(this->start());
    const std::string id = this->createRestricted(",\"duress\":{\"passphrase\":\"" + b64(DURESS) + "\",\"action\":\"decoy\"}");

    ASSERT_EQ(id.size(), 14u);
    ASSERT_EQ(this->putEntity(id, "real-entity")->status, 201);
    ASSERT_EQ(this->send("POST", "/api/v1/bases/" + id + "/lock", "{}")->status, 200);

    const httplib::Result decoy = this->unlock(id, DURESS);

    ASSERT_TRUE(decoy);
    ASSERT_EQ(decoy->status, 200) << decoy->body; // the same answer as the real passphrase
    EXPECT_EQ(this->send("GET", "/api/v1/b/" + id + "/entities/real-entity")->status, 404); // the decoy knows nothing of the real data
    ASSERT_EQ(this->send("POST", "/api/v1/bases/" + id + "/lock", "{}")->status, 200);
    ASSERT_EQ(this->unlock(id, PASS)->status, 200);
    EXPECT_EQ(this->send("GET", "/api/v1/b/" + id + "/entities/real-entity")->status, 200);
}

/* ------------------------------- panic, heartbeat ------------------------------- */

TEST_F(BasesE2e, PanicWipesTheBasesRevokesTheSessionAndEndsTheApp) {
    ASSERT_NO_FATAL_FAILURE(this->start());
    Listener events(this->_port, this->headers());

    ASSERT_TRUE(events.waitFor(": ready"));
    const std::string id = this->createRestricted();

    ASSERT_EQ(id.size(), 14u);
    const httplib::Result panic = this->send("POST", "/api/v1/panic");

    ASSERT_TRUE(panic);
    EXPECT_EQ(panic->status, 200) << panic->body;
    EXPECT_TRUE(has(panic, "\"wiped\":1"));
    EXPECT_TRUE(events.waitFor("event: wipe"));

    // The cookie is dead, the neutral page needs none
    httplib::Client http = this->client();
    const httplib::Result after = this->send("GET", "/api/v1/bases");
    const httplib::Result neutral = http.Get("/neutral");

    ASSERT_TRUE(after);
    EXPECT_EQ(after->status, 401);
    ASSERT_TRUE(neutral);
    EXPECT_EQ(neutral->status, 200);
    EXPECT_NE(neutral->get_header_value("Clear-Site-Data").find("storage"), std::string::npos);

    int status = -1;

    EXPECT_TRUE(this->_process.waitEnd(std::chrono::seconds(15), status)); // the app closes by itself a moment later
    EXPECT_EQ(status, 0);
}

TEST_F(BasesE2e, NoHeartbeatWipesASensitiveBaseAfterTheTtl) {
    ASSERT_NO_FATAL_FAILURE(this->start({"--heartbeat-ttl", "2"}));
    Listener events(this->_port, this->headers());

    ASSERT_TRUE(events.waitFor(": ready"));
    ASSERT_EQ(this->createRestricted().size(), 14u); // the unlock counts as a beat, then nothing comes
    EXPECT_TRUE(events.waitFor("event: wipe", std::chrono::seconds(12)));

    // The event goes out first, the cookies are revoked by the next step of the wipe: the 401 follows within a moment
    int status = 0;

    for (int i = 0; i < 50 && status != 401; ++i) {
        const httplib::Result after = this->send("GET", "/api/v1/bases");

        ASSERT_TRUE(after);
        status = after->status;
        if (status != 401) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    EXPECT_EQ(status, 401);
}

TEST_F(BasesE2e, BeatsKeepASensitiveBaseAlive) {
    ASSERT_NO_FATAL_FAILURE(this->start({"--heartbeat-ttl", "3"}));
    ASSERT_EQ(this->createRestricted().size(), 14u);
    for (int i = 0; i < 6; ++i) { // 6 s of beats every second: twice the TTL
        const httplib::Result beat = this->send("POST", "/api/v1/heartbeat");

        ASSERT_TRUE(beat);
        EXPECT_EQ(beat->status, 200);
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    EXPECT_EQ(this->send("GET", "/api/v1/bases")->status, 200);
}

/* ------------------------------- Open bases from the picker ------------------------------- */

TEST_F(BasesE2e, AnOpenBaseOpensFromThePickerAndReadOnlyRefusesTheWrites) {
    ASSERT_NO_FATAL_FAILURE(this->start());
    const httplib::Result created = this->send("POST", "/api/v1/bases", R"({"mode":"notebook","preset":"open","name":"Trip notes"})");

    ASSERT_TRUE(created);
    ASSERT_EQ(created->status, 201) << created->body;
    EXPECT_TRUE(has(created, "\"id\":\"trip-notes\""));
    EXPECT_EQ(this->send("POST", "/api/v1/bases/trip-notes/lock", "{}")->status, 409); // an Open base has nothing to lock
    EXPECT_EQ(this->send("POST", "/api/v1/bases/trip-notes/open", "{}")->status, 409); // already open
    EXPECT_EQ(this->_process.stop(), 0);

    ASSERT_NO_FATAL_FAILURE(this->start());
    const httplib::Result listing = this->send("GET", "/api/v1/bases");

    ASSERT_TRUE(listing);
    EXPECT_TRUE(has(listing, "\"id\":\"trip-notes\""));
    EXPECT_TRUE(has(listing, "\"open\":false"));
    EXPECT_EQ(this->send("GET", "/api/v1/b/trip-notes/pages")->status, 423); // listed, not opened: locked for the routes
    const httplib::Result opened = this->send("POST", "/api/v1/bases/trip-notes/open", "{\"readOnly\":true}");

    ASSERT_TRUE(opened);
    ASSERT_EQ(opened->status, 200) << opened->body;
    EXPECT_TRUE(has(opened, "\"readOnly\":true"));
    EXPECT_EQ(this->send("GET", "/api/v1/b/trip-notes/pages")->status, 200);
    const httplib::Result write = this->send("POST", "/api/v1/b/trip-notes/pages", R"({"author":"Ana Example","data":{"title":"Day one","body":"fake text"}})");

    ASSERT_TRUE(write);
    EXPECT_EQ(write->status, 403);
    EXPECT_TRUE(has(write, "storage.read_only"));
}

/* ------------------------------- the base of the command line ------------------------------- */

TEST_F(BasesE2e, AnEncryptedBaseOnTheCommandLineOpensThePickerWithItsIdForTheSelection) {
    ASSERT_NO_FATAL_FAILURE(this->start());
    const std::string id = this->createRestricted();

    ASSERT_EQ(id.size(), 14u);
    (void)this->_process.stop();

    // The same base, now given by its folder (elsewhere than the install folder, so it is not found by the scan)
    const std::filesystem::path folder = this->_dir / "elsewhere" / "case";

    std::filesystem::create_directories(folder.parent_path());
    std::filesystem::rename(this->_bases / id, folder);
    ASSERT_NO_FATAL_FAILURE(this->start({folder.string()}));

    const httplib::Result session = this->send("GET", "/api/v1/session");

    ASSERT_TRUE(session);
    EXPECT_TRUE(has(session, "\"launchBase\":\"case\"")) << session->body;
    const httplib::Result listing = this->send("GET", "/api/v1/bases");

    ASSERT_TRUE(listing);
    EXPECT_TRUE(has(listing, "\"id\":\"case\""));
    EXPECT_TRUE(has(listing, "\"locked\":true"));
    EXPECT_EQ(this->unlock("case", PASS)->status, 200);
}

TEST_F(BasesE2e, ABaseOnTheCommandLineInsideTheInstallFolderIsListedOnceAndOpen) {
    std::filesystem::create_directories(this->_dir / "bases");
    ASSERT_NO_FATAL_FAILURE(this->start({(this->_dir / "bases" / "notes").string()})); // a new base in the install folder

    const httplib::Result listing = this->send("GET", "/api/v1/bases");

    ASSERT_TRUE(listing);
    std::size_t count = 0;

    for (std::size_t at = listing->body.find("\"mode\":"); at != std::string::npos; at = listing->body.find("\"mode\":", at + 1)) ++count;
    EXPECT_EQ(count, 1u) << listing->body;
    EXPECT_TRUE(has(listing, "\"open\":true"));
    const httplib::Result session = this->send("GET", "/api/v1/session");

    ASSERT_TRUE(session);
    EXPECT_TRUE(has(session, "\"launchBase\":null"));
    EXPECT_EQ(this->send("GET", "/api/v1/b/notebook/pages")->status, 200); // it works
}
