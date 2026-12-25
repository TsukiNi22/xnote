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
##  Unit tests of the bases routes: list, create, unlock, lock, wipe, locked answers (fake opener, no socket)
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/api/routes/TransferRoutes.hpp"
#include "xnote/install/BaseCatalog.hpp"
#include "xnote/install/FakeOpener.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/server/Router.hpp"
#include "xnote/api/Support.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/api/Api.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <filesystem>
#include <functional>
#include <utility>
#include <memory>
#include <string>
#include <vector>

using xnote::server::Method;

/* ------------------------------- fixture ------------------------------- */

namespace {

// base64 of fake passphrases: "fake passphrase one" / "fake wrong passphrase" / "fake duress passphrase"
const std::string PASS = "ZmFrZSBwYXNzcGhyYXNlIG9uZQ==";
const std::string WRONG = "ZmFrZSB3cm9uZyBwYXNzcGhyYXNl";
const std::string DURESS = "ZmFrZSBkdXJlc3MgcGFzc3BocmFzZQ==";

class BasesTest: public ::testing::Test {
    protected:
        tests::install::TempDir _root;
        tests::install::FakeOpener _opener;
        xnote::server::Router _router;
        xnote::api::Api _api;
        std::unique_ptr<xnote::install::BaseCatalog> _catalog;
        std::vector<std::pair<std::string, std::string>> _events;

        void SetUp(void) override
        {
            this->_opener.add(this->_root, "notes", "notebook", 0, "Notes");
            this->_opener.add(this->_root, "b-aaaaaaaaaaaa", "vault", 3, "Otter", "fake passphrase one");
            this->start(false);
        }

        void start(const bool mainRole)
        {
            this->_catalog = std::make_unique<xnote::install::BaseCatalog>(this->_opener, std::vector<std::filesystem::path>{this->_root.path()}, mainRole);
            this->_api.setPublisher([this](const std::string_view type, const std::string_view json) {this->_events.emplace_back(std::string(type), std::string(json));});
            this->_api.setCatalog(*this->_catalog);
            this->_api.install(this->_router);
        }

        xnote::server::Response call(const Method method, const std::string& target, const std::string& body = "", const bool remote = false)
        {
            xnote::server::Request request;

            request.method = method;
            request.path = target;
            request.remote = remote; // sent by a paired device, through the tunnel
            if (method == Method::Post && (target == "/api/v1/bases" || target.ends_with("/unlock") || target == "/api/v1/migration/run")) { // the server streams these bodies into a SecureBuffer
                request.secret = std::make_shared<xnote::crypto::SecureBuffer>(xnote::crypto::SecureBuffer::from({reinterpret_cast<const std::uint8_t*>(body.data()), body.size()}));
            } else request.body = body;
            return this->_router.dispatch(request);
        }

        xnote::server::Response unlock(const std::string& passphrase, const std::string& extra = "", const std::string& id = "b-aaaaaaaaaaaa") {return this->call(Method::Post, "/api/v1/bases/" + id + "/unlock", "{\"passphrase\":\"" + passphrase + "\"" + extra + "}");};
};

bool has(const xnote::server::Response& response, const std::string& text)
{
    return response.body.find(text) != std::string::npos;
}

const std::string CREATE_OPEN = R"({"mode":"notebook","preset":"open","name":"Trip notes"})";
const std::string CREATE_VAULT = "{\"mode\":\"vault\",\"preset\":\"restricted\",\"name\":\"Accounts\",\"passphrase\":\"" + PASS + "\"}";

} // namespace

/* ------------------------------- list ------------------------------- */

TEST_F(BasesTest, ListShowsEveryBaseWithTheClearFieldsOfTheLockedOnes) {
    const xnote::server::Response response = this->call(Method::Get, "/api/v1/bases");

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, R"("id":"notes")"));
    EXPECT_TRUE(has(response, R"("id":"b-aaaaaaaaaaaa")"));
    EXPECT_TRUE(has(response, R"("alias":"Otter")"));
    EXPECT_TRUE(has(response, R"("displayName":null)"));
    EXPECT_TRUE(has(response, R"("encrypted":true)"));
    EXPECT_TRUE(has(response, R"("sensitive":true)"));
    EXPECT_TRUE(has(response, R"("level":3)"));
    EXPECT_TRUE(has(response, R"("kind":"sealed")"));
    EXPECT_TRUE(has(response, R"("locked":true)"));
    EXPECT_TRUE(has(response, R"("refused":false)"));
    EXPECT_FALSE(has(response, "Otter (real)")); // the real name stays encrypted
    EXPECT_TRUE(has(response, R"("owner":null)")); // null while locked
    EXPECT_EQ(response.body.find("owner.example"), response.body.rfind("owner.example")); // only the Open base shows its owner
    EXPECT_TRUE(has(response, R"("name":null,"mode":"vault")"));
    EXPECT_TRUE(has(response, "Notes (real)")); // an Open base shows its name
}

TEST_F(BasesTest, ListShowsTheDisplayNameInClear) {
    this->_opener.bases.at(this->_root.sub("b-aaaaaaaaaaaa")).entry.displayName = "Holiday photos";
    const xnote::server::Response response = this->call(Method::Get, "/api/v1/bases");

    EXPECT_TRUE(has(response, R"("displayName":"Holiday photos")"));
}

TEST_F(BasesTest, MainRoleListsTheNonOpenBasesLockedAndRefused) {
    tests::install::FakeOpener& opener = this->_opener;
    xnote::server::Router router;
    xnote::api::Api api;
    xnote::install::BaseCatalog catalog(opener, std::vector<std::filesystem::path>{this->_root.path()}, true);

    api.setCatalog(catalog);
    api.install(router);
    xnote::server::Request request;

    request.method = Method::Get;
    request.path = "/api/v1/bases";
    const xnote::server::Response response = router.dispatch(request);

    EXPECT_TRUE(has(response, R"("refused":true)"));
    EXPECT_TRUE(has(response, R"("refused":false)"));
}

TEST_F(BasesTest, AppBasesStayListedAndOpenBasesAreMarkedOpen) {
    tests::api::FakeStore store;
    xnote::api::BaseInfo info;

    info.id = "extra";
    info.name = "Extra";
    info.mode = "notebook";
    this->_api.addBase(info, store);
    xnote::api::BaseInfo opened;

    opened.id = "notes";
    opened.name = "Notes (real)";
    opened.mode = "notebook";
    this->_api.addBase(opened, store);
    const xnote::server::Response response = this->call(Method::Get, "/api/v1/bases");

    EXPECT_TRUE(has(response, R"("id":"extra")"));
    EXPECT_TRUE(has(response, R"("id":"notes")"));
    EXPECT_TRUE(has(response, R"("open":true)"));
}

/* ------------------------------- records of a base that is not unlocked ------------------------------- */

TEST_F(BasesTest, ARecordRouteOfALockedBaseAnswers423) {
    const xnote::server::Response response = this->call(Method::Get, "/api/v1/b/b-aaaaaaaaaaaa/pages");

    EXPECT_EQ(response.status, 423);
    EXPECT_TRUE(has(response, "api.base_locked"));
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/nothing/pages").status, 404);
}

/* ------------------------------- create ------------------------------- */

TEST_F(BasesTest, CreateAnOpenBase) {
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/bases", CREATE_OPEN);

    EXPECT_EQ(response.status, 201);
    EXPECT_TRUE(has(response, R"("id":"trip-notes")"));
    EXPECT_TRUE(has(response, R"("locked":false)"));
    EXPECT_TRUE(has(response, R"("open":true)"));
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/trip-notes/pages").status, 200); // its records are served at once
    EXPECT_TRUE(has(this->call(Method::Get, "/api/v1/bases"), R"("id":"trip-notes")"));
}

TEST_F(BasesTest, CreateASealedBaseUnlockedWithItsPassphrase) {
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/bases", CREATE_VAULT);

    EXPECT_EQ(response.status, 201);
    EXPECT_TRUE(has(response, R"("kind":"sealed")"));
    EXPECT_TRUE(has(response, R"("encrypted":true)"));
    EXPECT_TRUE(has(response, R"("locked":false)"));
    EXPECT_TRUE(has(response, R"("name":"Accounts")"));
    EXPECT_FALSE(has(response, PASS));
    const std::size_t at = response.body.find("\"id\":\"") + 6;
    const std::string id = response.body.substr(at, response.body.find('"', at) - at);

    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/" + id + "/entries").status, 200);
    ASSERT_NE(this->_opener.bases.find(this->_root.sub(id)), this->_opener.bases.end());
    EXPECT_EQ(this->_opener.bases.at(this->_root.sub(id)).passphrase, "fake passphrase one");
}

TEST_F(BasesTest, CreateWithEveryOption) {
    const std::string body = "{\"mode\":\"profiler\",\"preset\":\"custom\",\"encrypted\":true,\"sensitive\":false,\"name\":\"Case\",\"owner\":\"me\","
        "\"theme\":\"minerals\",\"displayName\":\"Holiday photos\",\"displayNameAck\":true,\"passphrase\":\"" + PASS + "\","
        "\"duress\":{\"passphrase\":\"" + DURESS + "\",\"action\":\"wipe\"},\"maxFailures\":3}";
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/bases", body);

    EXPECT_EQ(response.status, 201);
    EXPECT_TRUE(has(response, R"("level":1)"));
    EXPECT_TRUE(has(response, R"("displayName":"Holiday photos")"));
    EXPECT_TRUE(has(response, R"("sensitive":false)"));
    const std::size_t at = response.body.find("\"id\":\"") + 6;
    const tests::install::FakeOpener::Fake& fake = this->_opener.bases.at(this->_root.sub(response.body.substr(at, response.body.find('"', at) - at)));

    EXPECT_EQ(fake.duress, "fake duress passphrase");
    EXPECT_EQ(fake.duressAction, "wipe");
    EXPECT_EQ(fake.maxFailures, 3);
}

TEST_F(BasesTest, CreateRefusals) {
    const std::function<xnote::server::Response(const std::string&)> status = [this](const std::string& body) {return this->call(Method::Post, "/api/v1/bases", body);};
    xnote::server::Response response = status(R"({"mode":"notebook","preset":"restricted","name":"x"})");

    EXPECT_EQ(response.status, 400);
    EXPECT_TRUE(has(response, "install.invalid_level"));
    response = status(R"({"mode":"vault","preset":"open","name":"x"})");
    EXPECT_TRUE(has(response, "install.invalid_level"));
    response = status(R"({"mode":"vault","preset":"restricted","name":"x"})");
    EXPECT_EQ(response.status, 400);
    EXPECT_TRUE(has(response, "install.invalid_passphrase"));
    response = status(R"({"mode":"vault","preset":"restricted","name":"x","passphrase":"%%%"})");
    EXPECT_TRUE(has(response, "install.invalid_passphrase"));
    response = status(R"({"mode":"vault","preset":"restricted","name":"x","passphrase":"Zm9v","displayName":"Clear"})");
    EXPECT_TRUE(has(response, "install.invalid_alias"));
    response = status(R"({"mode":"vault","preset":"restricted","name":"x","passphrase":"Zm9v","alias":"bad/alias"})");
    EXPECT_TRUE(has(response, "install.invalid_alias"));
    for (const std::string bad: {std::string(""), std::string("[]"), std::string("not json"), std::string(R"({"mode":"wiki","preset":"open","name":"x"})"), std::string(R"({"mode":"notebook","preset":"open"})"),
                                 std::string(R"({"mode":"notebook","preset":"open","name":5})"), std::string(R"({"mode":"notebook","preset":"open","name":"x","alias":"Otter"})"),
                                 std::string(R"({"mode":"profiler","preset":"custom","encrypted":"yes","name":"x"})"), std::string(R"({"mode":"profiler","preset":"open","name":"x","maxFailures":"3"})"),
                                 std::string(R"({"mode":"vault","preset":"restricted","name":"x","passphrase":"Zm9v","duress":5})"),
                                 std::string(R"({"mode":"vault","preset":"restricted","name":"x","passphrase":"Zm9v","duress":{"action":"wipe"}})")}) {
        response = status(bad);
        EXPECT_EQ(response.status, 400) << bad;
    }
    EXPECT_EQ(this->_opener.bases.size(), 2U);
}

TEST_F(BasesTest, ABodyThatKeepsAPassphraseInTheClearIsRefused) {
    for (const std::string body: {"{\"mode\":\"vault\",\"preset\":\"restricted\",\"name\":\"x\",\"passphrase\":\"Zm9v\",\"passphrase\":\"YmFy\"}",
                                  "{\"mode\":\"vault\",\"preset\":\"restricted\",\"name\":\"x\",\"pass\\u0070hrase\":\"Zm9v\"}"}) {
        const xnote::server::Response response = this->call(Method::Post, "/api/v1/bases", body);

        EXPECT_EQ(response.status, 400) << body;
        EXPECT_EQ(this->_opener.bases.size(), 2U);
    }
}

TEST_F(BasesTest, ABigBodyIsRefused) {
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/bases", "{\"name\":\"" + std::string(20000, 'a') + "\"}");

    EXPECT_EQ(response.status, 413);
}

TEST_F(BasesTest, CreateInTheMainAppRoleIsOpenOnly) {
    this->_catalog = std::make_unique<xnote::install::BaseCatalog>(this->_opener, std::vector<std::filesystem::path>{this->_root.path()}, true);
    xnote::server::Router router;
    xnote::api::Api api;

    api.setCatalog(*this->_catalog);
    api.install(router);
    xnote::server::Request request;

    request.method = Method::Post;
    request.path = "/api/v1/bases";
    request.secret = std::make_shared<xnote::crypto::SecureBuffer>(xnote::crypto::SecureBuffer::from({reinterpret_cast<const std::uint8_t*>(CREATE_VAULT.data()), CREATE_VAULT.size()}));
    const xnote::server::Response response = router.dispatch(request);

    EXPECT_EQ(response.status, 403);
    EXPECT_TRUE(has(response, "install.level_refused"));
}

TEST_F(BasesTest, WithoutACatalogTheRoutesDoNotExist) {
    xnote::server::Router router;
    xnote::api::Api api;

    api.install(router);
    xnote::server::Request request;

    request.method = Method::Post;
    request.path = "/api/v1/bases";
    request.body = CREATE_OPEN;
    EXPECT_EQ(router.dispatch(request).status, 404);
    request.path = "/api/v1/bases/x/unlock";
    EXPECT_EQ(router.dispatch(request).status, 404);
    request.path = "/api/v1/bases/x/lock";
    EXPECT_EQ(router.dispatch(request).status, 404);
}

/* ------------------------------- unlock ------------------------------- */

TEST_F(BasesTest, UnlockOpensTheBaseAndServesItsRecords) {
    const xnote::server::Response response = this->unlock(PASS);

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, R"("locked":false)"));
    EXPECT_TRUE(has(response, R"("open":true)"));
    EXPECT_TRUE(has(response, R"x("name":"Otter (real)")x"));
    EXPECT_TRUE(has(response, R"("readOnly":false)"));
    EXPECT_FALSE(has(response, PASS));
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/b-aaaaaaaaaaaa/entries").status, 200);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/b/b-aaaaaaaaaaaa/entries", R"({"data":{"type":"note","title":"Fake note"}})").status, 201);
    EXPECT_TRUE(has(this->call(Method::Get, "/api/v1/bases"), R"("locked":false)"));
}

TEST_F(BasesTest, TheOpenerReceivesTheDecodedPassphrase) {
    (void)this->unlock(PASS);
    ASSERT_TRUE(this->_opener.lastPassphrase.has_value());
    EXPECT_EQ(tests::install::text(*this->_opener.lastPassphrase), "fake passphrase one");
}

TEST_F(BasesTest, UnlockReadOnlyRefusesTheWrites) {
    const xnote::server::Response response = this->unlock(PASS, R"(,"readOnly":true)");

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, R"("readOnly":true)"));
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/b-aaaaaaaaaaaa/entries").status, 200);
    const xnote::server::Response write = this->call(Method::Post, "/api/v1/b/b-aaaaaaaaaaaa/entries", R"({"data":{"a":1}})");

    EXPECT_EQ(write.status, 403);
    EXPECT_TRUE(has(write, "storage.read_only"));
}

TEST_F(BasesTest, WrongPassphraseAnswers403WithTheFailuresLeft) {
    xnote::server::Response response = this->unlock(WRONG);

    EXPECT_EQ(response.status, 403);
    EXPECT_TRUE(has(response, "install.wrong_passphrase"));
    EXPECT_TRUE(has(response, R"("remaining":4)"));
    response = this->unlock(WRONG);
    EXPECT_TRUE(has(response, R"("remaining":3)"));
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/b-aaaaaaaaaaaa/entries").status, 423);
}

TEST_F(BasesTest, WrongPassphraseWithoutSelfDestructHasANullCounter) {
    this->_opener.bases.at(this->_root.sub("b-aaaaaaaaaaaa")).maxFailures = 0;

    EXPECT_TRUE(has(this->unlock(WRONG), R"("remaining":null)"));
}

TEST_F(BasesTest, SelfDestructAnswers410ThenEveryCallDoes) {
    this->_opener.bases.at(this->_root.sub("b-aaaaaaaaaaaa")).maxFailures = 2;

    EXPECT_EQ(this->unlock(WRONG).status, 403);
    xnote::server::Response response = this->unlock(WRONG);

    EXPECT_EQ(response.status, 410);
    EXPECT_TRUE(has(response, "install.base_destroyed"));
    EXPECT_EQ(this->unlock(PASS).status, 410);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/b-aaaaaaaaaaaa/lock").status, 410);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/b-aaaaaaaaaaaa/entries").status, 410);
    EXPECT_FALSE(has(this->call(Method::Get, "/api/v1/bases"), "b-aaaaaaaaaaaa"));
}

TEST_F(BasesTest, UnlockRefusals) {
    EXPECT_EQ(this->unlock(PASS, "", "nothing").status, 404);
    xnote::server::Response response = this->unlock(PASS, "", "notes");

    EXPECT_EQ(response.status, 409);
    EXPECT_TRUE(has(response, "install.not_sealed"));
    EXPECT_EQ(this->_opener.unlocks, 0);
    EXPECT_EQ(this->unlock(PASS).status, 200);
    response = this->unlock(PASS);
    EXPECT_EQ(response.status, 409);
    EXPECT_TRUE(has(response, "install.already_unlocked"));
}

TEST_F(BasesTest, UnlockBodyRefusals) {
    const std::function<xnote::server::Response(const std::string&)> post = [this](const std::string& body) {return this->call(Method::Post, "/api/v1/bases/b-aaaaaaaaaaaa/unlock", body);};

    EXPECT_TRUE(has(post("{}"), "install.invalid_passphrase"));
    EXPECT_TRUE(has(post(R"({"passphrase":"%%%"})"), "install.invalid_passphrase"));
    EXPECT_TRUE(has(post(R"({"passphrase":""})"), "install.invalid_passphrase"));
    EXPECT_EQ(post("").status, 400);
    EXPECT_EQ(post("[]").status, 400);
    EXPECT_EQ(post(R"({"passphrase":12})").status, 400);
    EXPECT_EQ(post("{\"passphrase\":\"" + PASS + "\",\"readOnly\":\"yes\"}").status, 400);
    EXPECT_EQ(post("{\"passphrase\":\"" + PASS + "\",\"passphrase\":\"" + WRONG + "\"}").status, 400);
    EXPECT_EQ(post(std::string(20000, ' ')).status, 413);
    EXPECT_EQ(this->_opener.unlocks, 0);
}

TEST_F(BasesTest, TheMainAppRoleRefusesToUnlockWithoutReadingTheBody) {
    this->_catalog = std::make_unique<xnote::install::BaseCatalog>(this->_opener, std::vector<std::filesystem::path>{this->_root.path()}, true);
    xnote::server::Router router;
    xnote::api::Api api;

    api.setCatalog(*this->_catalog);
    api.install(router);
    xnote::server::Request request;

    request.method = Method::Post;
    request.path = "/api/v1/bases/b-aaaaaaaaaaaa/unlock";
    request.body = "not even JSON";
    const xnote::server::Response response = router.dispatch(request);

    EXPECT_EQ(response.status, 403);
    EXPECT_TRUE(has(response, "install.level_refused"));
    EXPECT_EQ(this->_opener.unlocks, 0);
}

/* ------------------------------- lock ------------------------------- */

TEST_F(BasesTest, LockClosesTheBaseSendsTheEventAndClearsTheSite) {
    (void)this->unlock(PASS);
    this->_events.clear();
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/bases/b-aaaaaaaaaaaa/lock");

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, R"("locked":true)"));
    EXPECT_TRUE(has(response, R"("name":null)"));
    EXPECT_EQ(response.headers.at("Clear-Site-Data"), "\"cache\", \"storage\"");
    ASSERT_EQ(this->_events.size(), 1U);
    EXPECT_EQ(this->_events[0].first, "lock");
    EXPECT_EQ(this->_events[0].second, R"({"base":"b-aaaaaaaaaaaa"})");
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/b-aaaaaaaaaaaa/entries").status, 423);
    EXPECT_EQ(this->unlock(PASS).status, 200); // and unlock again
}

TEST_F(BasesTest, LockIsIdempotentAndSilentWhenAlreadyLocked) {
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/bases/b-aaaaaaaaaaaa/lock");

    EXPECT_EQ(response.status, 200);
    EXPECT_TRUE(has(response, R"("locked":true)"));
    EXPECT_TRUE(this->_events.empty());
}

TEST_F(BasesTest, LockRefusals) {
    xnote::server::Response response = this->call(Method::Post, "/api/v1/bases/notes/lock");

    EXPECT_EQ(response.status, 409);
    EXPECT_TRUE(has(response, "install.not_sealed"));
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/nothing/lock").status, 404);
}

TEST_F(BasesTest, ALastSaveThatFailsAnswers500ButTheBaseIsLockedAndTheEventSent) {
    (void)this->unlock(PASS);
    this->_events.clear();
    this->_opener.failLock = true;
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/bases/b-aaaaaaaaaaaa/lock");

    EXPECT_EQ(response.status, 500);
    EXPECT_TRUE(has(response, "storage.io"));
    ASSERT_EQ(this->_events.size(), 1U);
    EXPECT_EQ(this->_events[0].first, "lock");
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/b-aaaaaaaaaaaa/entries").status, 423);
}

TEST_F(BasesTest, TheGuardLocksWithoutARequest) {
    (void)this->unlock(PASS);
    this->_events.clear();
    this->_api.lockBase("b-aaaaaaaaaaaa");
    EXPECT_EQ(this->_events.size(), 1U);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/b-aaaaaaaaaaaa/entries").status, 423);
    EXPECT_EQ(this->_opener.locks, 1);
}

/* ------------------------------- wipe ------------------------------- */

TEST_F(BasesTest, WipeAllZeroesWithoutSavingAndSendsNoEvent) {
    (void)this->unlock(PASS);
    (void)this->call(Method::Post, "/api/v1/bases", CREATE_VAULT);
    this->_events.clear();
    this->_api.wipeAll();
    EXPECT_TRUE(this->_events.empty()); // the guard sends the `wipe` event before it calls wipeAll
    EXPECT_EQ(this->_opener.wipes, 2);
    EXPECT_EQ(this->_opener.locks, 0);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/b-aaaaaaaaaaaa/entries").status, 423);
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/notes/pages").status, 423); // found but never opened here: locked, not unknown
}

TEST_F(BasesTest, WipeAllLeavesTheOpenBasesServed) {
    tests::api::FakeStore store;
    xnote::api::BaseInfo info;

    info.id = "main";
    info.mode = "notebook";
    this->_api.addBase(info, store);
    this->_api.wipeAll();
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/main/pages").status, 200);
}

/* ------------------------------- open, observer ------------------------------- */

TEST_F(BasesTest, OpenOpensAnOpenBaseWithoutABody) {
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/bases/notes/open");

    EXPECT_EQ(response.status, 200) << response.body;
    EXPECT_TRUE(has(response, R"("id":"notes")"));
    EXPECT_TRUE(has(response, R"("open":true)"));
    EXPECT_TRUE(has(response, R"("readOnly":false)"));
    EXPECT_EQ(this->call(Method::Get, "/api/v1/b/notes/pages").status, 200);
}

TEST_F(BasesTest, OpenReadOnlyRefusesTheWrites) {
    const xnote::server::Response response = this->call(Method::Post, "/api/v1/bases/notes/open", R"({"readOnly":true})");

    EXPECT_EQ(response.status, 200) << response.body;
    EXPECT_TRUE(has(response, R"("readOnly":true)"));
    const xnote::server::Response write = this->call(Method::Post, "/api/v1/b/notes/pages", R"({"author":"Ana Example","data":{"title":"x"}})");

    EXPECT_EQ(write.status, 403);
    EXPECT_TRUE(has(write, "storage.read_only"));
}

TEST_F(BasesTest, OpenAnswersTheErrorsOfTheCatalog) {
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/b-aaaaaaaaaaaa/open").status, 409); // install.sealed
    EXPECT_TRUE(has(this->call(Method::Post, "/api/v1/bases/b-aaaaaaaaaaaa/open"), "install.sealed"));
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/nothing/open").status, 404);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/notes/open", R"({"passphrase":"ZmFrZQ=="})").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/notes/open", "[1]").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/notes/open").status, 200);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/notes/open").status, 409); // already open
}

TEST_F(BasesTest, TheObserverHearsTheOpenedAndTheLockedBases) {
    std::vector<std::pair<std::string, bool>> heard;

    this->_api.setObserver([&heard](const std::string& id, const bool opened) {heard.emplace_back(id, opened);});
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/notes/open").status, 200);
    EXPECT_EQ(this->unlock(WRONG).status, 403); // nothing opened: nothing heard
    EXPECT_EQ(this->unlock(PASS).status, 200);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases/b-aaaaaaaaaaaa/lock", "{}").status, 200);
    EXPECT_EQ(this->call(Method::Post, "/api/v1/bases", CREATE_VAULT).status, 201);
    ASSERT_EQ(heard.size(), 4u);
    EXPECT_EQ(heard[0], std::make_pair(std::string("notes"), true));
    EXPECT_EQ(heard[1], std::make_pair(std::string("b-aaaaaaaaaaaa"), true));
    EXPECT_EQ(heard[2], std::make_pair(std::string("b-aaaaaaaaaaaa"), false));
    EXPECT_TRUE(heard[3].second);
}

TEST_F(BasesTest, AnObserverThatThrowsDoesNotStopTheRequest) {
    this->_api.setObserver([](const std::string&, const bool) {throw utils::exception::ErrorException(utils::exception::InternalCode::Undefined, "guard failure");});
    EXPECT_EQ(this->unlock(PASS).status, 200);
}

/* ------------------------------- paired device ------------------------------- */

TEST_F(BasesTest, APairedDeviceNeverAllowsMoreFailuresOnABase) {
    const std::string settings = "/api/v1/bases/b-aaaaaaaaaaaa/settings";
    const std::function<int(const std::string&, const bool)> limit = [this, &settings](const std::string& body, const bool remote) {return this->call(Method::Put, settings, body, remote).status;};

    ASSERT_EQ(this->unlock(PASS).status, 200);
    const xnote::server::Response refused = this->call(Method::Put, settings, R"({"maxFailures":0})", true);

    EXPECT_EQ(refused.status, 403);
    EXPECT_TRUE(has(refused, "server.protection_host_only"));
    EXPECT_EQ(limit(R"({"maxFailures":6})", true), 403); // the default is 5
    EXPECT_EQ(this->_opener.listings, 0);
    EXPECT_EQ(limit(R"({"maxFailures":3})", true), 200);
    EXPECT_EQ(limit(R"({"maxFailures":3})", true), 200);
    EXPECT_EQ(limit(R"({"maxFailures":5})", true), 403);
    EXPECT_EQ(limit(R"({"maxFailures":0})", false), 200); // the computer decides
    EXPECT_EQ(limit(R"({"maxFailures":10})", true), 200); // from none, any limit protects more
    EXPECT_EQ(limit(R"({"alias":"Heron"})", true), 200);
}

TEST_F(BasesTest, APairedDeviceMovesNothingToALessProtectedBase) {
    xnote::api::TransferRoutes transfer(this->_api);
    const std::string move = R"({"from":"b-aaaaaaaaaaaa","to":"notes","confirm":true,"confirmAgain":true})";

    transfer.install(this->_router);
    ASSERT_EQ(this->unlock(PASS).status, 200);
    ASSERT_EQ(this->call(Method::Post, "/api/v1/bases/notes/open").status, 200);
    const xnote::server::Response refused = this->call(Method::Post, "/api/v1/migration/run", move, true);

    EXPECT_EQ(refused.status, 403);
    EXPECT_TRUE(has(refused, "server.protection_host_only"));
    EXPECT_FALSE(has(this->call(Method::Post, "/api/v1/migration/run", move), "server.protection_host_only"));
}
