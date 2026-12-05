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
##  @file Routes.cpp

File Description:
##  Tests of the guard through the real server: heartbeat, panic (event, 401, ticket refused), /neutral, the secret body
\**************************************************************/

#include "xnote/crypto/SecureBuffer.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/guard/GuardType.hpp"
#include "xnote/server/Server.hpp"
#include "xnote/guard/Guard.hpp"
#include <gtest/gtest.h>
#include <httplib.h>
#include <optional>
#include <future>
#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <atomic>
#include <mutex>

using namespace std::chrono_literals;

/* ------------------------------- fixture ------------------------------- */

namespace {

class GuardRoutes: public ::testing::Test {
    protected:
        std::unique_ptr<xnote::server::Server> _server;
        std::unique_ptr<xnote::guard::Guard> _guard;
        std::atomic<int> _seen = 0; // requests seen by the observer
        std::atomic<bool> _zeroed = false;
        std::mutex _lock;
        std::string _secret; // what the fake unlock route read from Request::secret
        bool _bodyEmpty = false;
        std::string _cookie;

        void SetUp(void) override
        {
            xnote::server::ServerConfig config;
            xnote::guard::WipeSteps steps;
            xnote::guard::Sources sources;

            config.maxSecretBody = 64;
            this->_server = std::make_unique<xnote::server::Server>(config);
            steps.announce = [this]() {this->_server->publish("wipe", "{}");};
            steps.zero = [this]() {this->_zeroed = true;};
            steps.revoke = [this]() {this->_server->revoke();};
            sources.screenLocked = []() {return std::optional<bool>();}; // no session bus in the tests
            this->_guard = std::make_unique<xnote::guard::Guard>(xnote::guard::GuardConfig{}, std::move(steps), std::move(sources));
            this->_guard->install(this->_server->getRouter());
            this->_server->setObserver([this](const xnote::server::Request& request) {
                ++this->_seen;
                this->_guard->observe(request);
            });
            this->_server->getRouter().add(xnote::server::Method::Post, "/api/v1/bases/{b}/unlock", [this](const xnote::server::Request& request) {
                std::lock_guard lock(this->_lock);
                xnote::server::Response response;

                this->_bodyEmpty = request.body.empty();
                this->_secret = request.secret ? std::string(reinterpret_cast<const char*>(request.secret->data()), request.secret->size()) : "<none>";
                response.body = "{\"data\":{},\"rev\":0}";
                return response;
            });
            this->_server->start();
            this->login();
        }

        void TearDown(void) override
        {
            this->_guard->stop();
            this->_server->stop();
        }

        httplib::Client client(void) const
        {
            httplib::Client http("127.0.0.1", this->_server->getPort());

            http.set_connection_timeout(2);
            http.set_read_timeout(5);
            return http;
        }

        std::string origin(void) const {return "http://127.0.0.1:" + std::to_string(this->_server->getPort());};

        void login(void)
        {
            const std::string url = this->_server->getLaunchUrl();
            httplib::Client http = this->client();
            const httplib::Result result = http.Get(url.substr(url.find("/?")));

            ASSERT_TRUE(result);
            ASSERT_EQ(result->status, 302);
            const std::string set = result->get_header_value("Set-Cookie");

            this->_cookie = set.substr(0, set.find(';'));
        }

        httplib::Headers authorized(void) const {return {{"Cookie", this->_cookie}, {"Origin", this->origin()}};}

        static bool securePages(void) // the bodies of task 2.A: SecureBuffer holds bytes
        {
            xnote::crypto::SecureBuffer probe(4);

            return probe.size() == 4;
        }
};

} // namespace

/* ------------------------------- heartbeat ------------------------------- */

TEST_F(GuardRoutes, HeartbeatAnswersTheTtl) {
    httplib::Client http = this->client();
    const httplib::Result result = http.Post("/api/v1/heartbeat", this->authorized(), "", "application/json");

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 200);
    EXPECT_EQ(result->body, "{\"data\":{\"ttl\":20},\"rev\":0}");
    EXPECT_EQ(result->get_header_value("Cache-Control"), "no-store");
}

TEST_F(GuardRoutes, HeartbeatNeedsTheSession) {
    httplib::Client http = this->client();
    const httplib::Result result = http.Post("/api/v1/heartbeat", {{"Origin", this->origin()}}, "", "application/json");

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 401);
}

TEST_F(GuardRoutes, TheObserverSeesTheRoutedRequests) {
    httplib::Client http = this->client();

    ASSERT_TRUE(http.Post("/api/v1/heartbeat", this->authorized(), "", "application/json"));
    ASSERT_TRUE(http.Get("/api/v1/nothing", this->authorized()));
    EXPECT_EQ(this->_seen.load(), 2);
}

/* ------------------------------- panic ------------------------------- */

TEST_F(GuardRoutes, PanicWipesAndRevokesTheCookie) {
    httplib::Client http = this->client();

    this->_guard->opened("b-1", "/nowhere/b-1", true);
    const httplib::Result result = http.Post("/api/v1/panic", this->authorized(), "", "application/json");

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 200);
    EXPECT_EQ(result->body, "{\"data\":{\"wiped\":1},\"rev\":0}");
    EXPECT_TRUE(this->_zeroed.load());
    EXPECT_EQ(this->_guard->reason(), xnote::guard::Reason::Panic);

    const httplib::Result after = http.Post("/api/v1/heartbeat", this->authorized(), "", "application/json");
    ASSERT_TRUE(after);
    EXPECT_EQ(after->status, 401);
    EXPECT_NE(after->body.find("server.unauthorized"), std::string::npos);
    const httplib::Result again = http.Post("/api/v1/panic", this->authorized(), "", "application/json");
    ASSERT_TRUE(again);
    EXPECT_EQ(again->status, 401);
}

TEST_F(GuardRoutes, ANewTicketNeverRedeemsAfterAPanic) {
    httplib::Client http = this->client();

    ASSERT_TRUE(http.Post("/api/v1/panic", this->authorized(), "", "application/json"));
    const std::string url = this->_server->getLaunchUrl();
    const httplib::Result result = http.Get(url.substr(url.find("/?")));

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 403);
    EXPECT_TRUE(result->get_header_value("Set-Cookie").empty());
}

TEST_F(GuardRoutes, PanicSendsTheWipeEventThenEndsTheStream) {
    std::mutex lock;
    std::string received;
    std::atomic<bool> ready = false;
    std::future<void> stream = std::async(std::launch::async, [&]() {
        httplib::Client http = this->client();

        (void)http.Get("/api/v1/events", this->authorized(), [&](const char* data, const std::size_t size) {
            std::lock_guard guard(lock);

            received.append(data, size);
            if (received.find(": ready") != std::string::npos) ready = true;
            return true;
        });
    });
    const std::chrono::steady_clock::time_point limit = std::chrono::steady_clock::now() + 5s;

    while (!ready && std::chrono::steady_clock::now() < limit)
        std::this_thread::sleep_for(5ms);
    ASSERT_TRUE(ready.load());
    httplib::Client http = this->client();
    ASSERT_TRUE(http.Post("/api/v1/panic", this->authorized(), "", "application/json"));
    ASSERT_EQ(stream.wait_for(10s), std::future_status::ready); // the stream ended by itself
    std::lock_guard guard(lock);
    EXPECT_NE(received.find("event: wipe\ndata: {}\n\n"), std::string::npos);
}

/* ------------------------------- neutral ------------------------------- */

TEST_F(GuardRoutes, NeutralIsServedWithoutCookie) {
    httplib::Client http = this->client();
    const httplib::Result result = http.Get("/neutral");

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 200);
    EXPECT_EQ(result->get_header_value("Content-Type"), "text/html; charset=utf-8");
    EXPECT_EQ(result->get_header_value("Cache-Control"), "no-store");
    EXPECT_EQ(result->get_header_value("Clear-Site-Data"), "\"cache\", \"storage\"");
    EXPECT_FALSE(result->get_header_value("Content-Security-Policy").empty());
    EXPECT_TRUE(result->get_header_value("Set-Cookie").empty());
    EXPECT_EQ(result->body.find("<script"), std::string::npos);
}

TEST_F(GuardRoutes, NeutralStillAnswersAfterAPanicButNotToAnotherHost) {
    httplib::Client http = this->client();

    ASSERT_TRUE(http.Post("/api/v1/panic", this->authorized(), "", "application/json"));
    const httplib::Result result = http.Get("/neutral");
    const httplib::Result rebound = http.Get("/neutral", httplib::Headers{{"Host", "attacker.example"}});

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 200);
    ASSERT_TRUE(rebound);
    EXPECT_EQ(rebound->status, 403);
}

/* ------------------------------- secret body ------------------------------- */

TEST_F(GuardRoutes, TheUnlockBodyGoesToTheSecureBufferOnly) {
    if (!securePages()) GTEST_SKIP() << "SecureBuffer bodies of task 2.A not in this tree";
    httplib::Client http = this->client();
    const std::string body = "{\"passphrase\":\"ZmFrZS1wYXNz\"}";
    const httplib::Result result = http.Post("/api/v1/bases/b-1/unlock", this->authorized(), body, "application/json");

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 200);
    std::lock_guard lock(this->_lock);
    EXPECT_TRUE(this->_bodyEmpty);
    EXPECT_EQ(this->_secret, body);
}

TEST_F(GuardRoutes, ASecretBodyOverTheLimitIs413) {
    httplib::Client http = this->client();
    const httplib::Result result = http.Post("/api/v1/bases/b-1/unlock", this->authorized(), std::string(65, 'a'), "application/json");

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 413);
    std::lock_guard lock(this->_lock);
    EXPECT_TRUE(this->_secret.empty()); // the route never ran
}

TEST_F(GuardRoutes, TheSecretRouteKeepsTheChecks) {
    httplib::Client http = this->client();
    const httplib::Result noCookie = http.Post("/api/v1/bases/b-1/unlock", {{"Origin", this->origin()}}, "{}", "application/json");
    const httplib::Result notJson = http.Post("/api/v1/bases/b-1/unlock", this->authorized(), "x", "text/plain");

    ASSERT_TRUE(noCookie);
    EXPECT_EQ(noCookie->status, 401);
    ASSERT_TRUE(notJson);
    EXPECT_EQ(notJson->status, 415);
}

TEST_F(GuardRoutes, OtherRoutesKeepTheirBody) {
    std::string seen;

    this->_server->stop();
    this->_server->getRouter().add(xnote::server::Method::Post, "/api/v1/b/{b}/pages", [&seen](const xnote::server::Request& request) {
        xnote::server::Response response;

        seen = request.secret ? "secret" : request.body;
        response.body = "{}";
        return response;
    });
    this->_server->start();
    this->login();
    httplib::Client again = this->client();
    ASSERT_TRUE(again.Post("/api/v1/b/main/pages", this->authorized(), "{\"title\":\"x\"}", "application/json"));
    EXPECT_EQ(seen, "{\"title\":\"x\"}");
}
