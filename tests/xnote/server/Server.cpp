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
##  @file Server.cpp

File Description:
##  Tests of the HTTP server on a real loopback socket: Host, Origin, ticket, cookie, limits, headers, events
\**************************************************************/

#include "xnote/server/ServerType.hpp"
#include "xnote/server/Server.hpp"
#include "xnote/api/Support.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/api/Api.hpp"
#include <condition_variable>
#include <gtest/gtest.h>
#include <string_view>
#include <httplib.h>
#include <chrono>
#include <thread>
#include <memory>
#include <string>
#include <mutex>

using Code = utils::exception::ExternalCode;

/* ------------------------------- fixture ------------------------------- */

namespace {

class ServerTest: public ::testing::Test {
    protected:
        std::unique_ptr<xnote::server::Server> _server;
        xnote::api::Api _api;
        tests::api::FakeStore _store;
        std::string _cookie; // "xn_session=<value>" after login()

        static xnote::server::ServerConfig config(void)
        {
            xnote::server::ServerConfig config;

            config.maxBody = 4096;
            config.maxStreams = 1;
            return config;
        }

        void SetUp(void) override
        {
            xnote::api::BaseInfo info;

            info.id = "main";
            this->_server = std::make_unique<xnote::server::Server>(config());
            this->_api.setPublisher([this](const std::string_view type, const std::string_view json) {this->_server->publish(type, json);});
            this->_api.install(this->_server->getRouter());
            this->_api.addBase(info, this->_store);
            this->_server->start();
        }

        void TearDown(void) override
        {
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

        // the launch url, as the browser follows it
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
};

bool has(const httplib::Result& result, const std::string& text)
{
    return result && result->body.find(text) != std::string::npos;
}

} // namespace

/* ------------------------------- start and stop ------------------------------- */

TEST(Server, NotStartedByDefault) {
    xnote::server::Server server;

    EXPECT_EQ(server.getPort(), 0);
    tests::api::expectCode([&] {(void)server.getLaunchUrl();}, Code::ServerNotStarted);
}

TEST(Server, RefusesAnyOtherAddressThanLoopback) {
    xnote::server::ServerConfig config;

    config.host = "0.0.0.0";
    xnote::server::Server server(config);
    tests::api::expectCode([&] {server.start();}, Code::ServerNotLoopback);
    EXPECT_EQ(server.getPort(), 0);
}

TEST(Server, PortInUseIsRefused) {
    xnote::server::Server first;

    first.start();

    xnote::server::ServerConfig config;

    config.port = first.getPort();
    xnote::server::Server second(config);
    tests::api::expectCode([&] {second.start();}, Code::ServerBind);
}

TEST(Server, StartTwiceIsHarmlessAndStopCanBeRepeated) {
    xnote::server::Server server;

    server.start();

    const std::uint16_t port = server.getPort();

    server.start();
    EXPECT_EQ(server.getPort(), port);
    EXPECT_NE(port, 0);
    server.stop();
    server.stop();
    EXPECT_EQ(server.getPort(), 0);
    tests::api::expectCode([&] {(void)server.getLaunchUrl();}, Code::ServerNotStarted);
}

TEST(Server, CanRestart) {
    xnote::server::Server server;

    server.start();
    server.stop();
    server.start();
    EXPECT_NE(server.getPort(), 0);

    httplib::Client http("127.0.0.1", server.getPort());

    http.set_read_timeout(5);
    EXPECT_TRUE(http.Get("/"));
}

TEST_F(ServerTest, LaunchUrlIsOnLoopbackWithATicket) {
    const std::string url = this->_server->getLaunchUrl();

    EXPECT_EQ(url.find("http://127.0.0.1:" + std::to_string(this->_server->getPort()) + "/?ticket="), 0U);
}

/* ------------------------------- host, ticket, cookie ------------------------------- */

TEST_F(ServerTest, BadHostIsRefusedBeforeAnythingElse) {
    this->login();

    httplib::Client http = this->client();
    httplib::Headers headers = this->authorized();

    headers.emplace("Host", "evil.example");

    const httplib::Result result = http.Get("/api/v1/session", headers);

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 403);
    EXPECT_TRUE(has(result, "server.bad_host"));
}

TEST_F(ServerTest, DnsRebindingHostWithTheRightPortIsRefused) {
    this->login();

    httplib::Client http = this->client();
    httplib::Headers headers = this->authorized();

    headers.emplace("Host", "rebind.example:" + std::to_string(this->_server->getPort()));

    const httplib::Result result = http.Get("/api/v1/session", headers);

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 403);
}

TEST_F(ServerTest, NoCookieIs401) {
    httplib::Client http = this->client();
    const httplib::Result page = http.Get("/");
    const httplib::Result api = http.Get("/api/v1/session");

    ASSERT_TRUE(page);
    ASSERT_TRUE(api);
    EXPECT_EQ(page->status, 401);
    EXPECT_EQ(api->status, 401);
    EXPECT_TRUE(has(api, "server.unauthorized"));
}

TEST_F(ServerTest, WrongCookieIs401) {
    httplib::Client http = this->client();
    const httplib::Result result = http.Get("/api/v1/session", httplib::Headers{{"Cookie", "xn_session=" + std::string(64, 'a')}});

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 401);
}

TEST_F(ServerTest, TicketGivesACookieOnceAndRedirects) {
    const std::string url = this->_server->getLaunchUrl();
    const std::string target = url.substr(url.find("/?"));
    httplib::Client http = this->client();
    const httplib::Result first = http.Get(target);

    ASSERT_TRUE(first);
    EXPECT_EQ(first->status, 302);
    EXPECT_EQ(first->get_header_value("Location"), "/");

    const std::string set = first->get_header_value("Set-Cookie");

    EXPECT_EQ(set.find("xn_session="), 0U);
    EXPECT_NE(set.find("HttpOnly"), std::string::npos);
    EXPECT_NE(set.find("SameSite=Strict"), std::string::npos);

    const httplib::Result again = http.Get(target);

    ASSERT_TRUE(again);
    EXPECT_EQ(again->status, 403);
    EXPECT_TRUE(has(again, "server.bad_ticket"));
    EXPECT_TRUE(again->get_header_value("Set-Cookie").empty());
}

TEST_F(ServerTest, WrongTicketIsRefused) {
    httplib::Client http = this->client();
    const httplib::Result result = http.Get("/?ticket=" + std::string(64, '0'));

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 403);
    EXPECT_TRUE(result->get_header_value("Set-Cookie").empty());
}

TEST_F(ServerTest, TicketOnAnotherPathDoesNotLogIn) {
    const std::string url = this->_server->getLaunchUrl();
    httplib::Client http = this->client();
    const httplib::Result result = http.Get("/api/v1/session?" + url.substr(url.find("ticket=")));

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 401);
    EXPECT_TRUE(result->get_header_value("Set-Cookie").empty());
}

TEST_F(ServerTest, LoggedInReadsTheApi) {
    this->login();

    httplib::Client http = this->client();
    const httplib::Result result = http.Get("/api/v1/session", this->authorized());

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 200);
    EXPECT_EQ(result->get_header_value("Content-Type").find("application/json"), 0U);
    EXPECT_TRUE(has(result, "\"role\":\"owner\""));
}

/* ------------------------------- origin ------------------------------- */

TEST_F(ServerTest, WriteWithoutOriginIsRefused) {
    this->login();

    httplib::Client http = this->client();
    const httplib::Result result = http.Post("/api/v1/b/main/pages", {{"Cookie", this->_cookie}}, R"({"data":{}})", "application/json");

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 403);
    EXPECT_TRUE(has(result, "server.bad_origin"));
}

TEST_F(ServerTest, ForeignOriginIsRefusedOnReadsAndWrites) {
    this->login();

    httplib::Client http = this->client();
    const httplib::Headers headers = {{"Cookie", this->_cookie}, {"Origin", "http://evil.example"}};
    const httplib::Result read = http.Get("/api/v1/session", headers);
    const httplib::Result write = http.Post("/api/v1/b/main/pages", headers, R"({"data":{}})", "application/json");

    ASSERT_TRUE(read);
    ASSERT_TRUE(write);
    EXPECT_EQ(read->status, 403);
    EXPECT_EQ(write->status, 403);
    EXPECT_FALSE(this->_store.get("pages", "gen1").has_value());
}

TEST_F(ServerTest, NullOriginIsRefused) {
    this->login();

    httplib::Client http = this->client();
    const httplib::Result result = http.Post("/api/v1/b/main/pages", {{"Cookie", this->_cookie}, {"Origin", "null"}}, R"({"data":{}})", "application/json");

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 403);
}

TEST_F(ServerTest, SameSiteOtherPortIsRefused) {
    this->login();

    httplib::Client http = this->client();
    httplib::Headers headers = this->authorized();

    headers.emplace("Sec-Fetch-Site", "same-site");

    const httplib::Result result = http.Get("/api/v1/session", headers);

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 403);
    headers.clear();
    headers = this->authorized();
    headers.emplace("Sec-Fetch-Site", "same-origin");
    EXPECT_EQ(http.Get("/api/v1/session", headers)->status, 200);
}

TEST_F(ServerTest, WriteWithTheRightOriginWorksEndToEnd) {
    this->login();

    httplib::Client http = this->client();
    const httplib::Result created = http.Post("/api/v1/b/main/pages", this->authorized(), R"({"author":"alice","data":{"title":"T"}})", "application/json");

    ASSERT_TRUE(created);
    EXPECT_EQ(created->status, 201);
    EXPECT_TRUE(has(created, "\"id\":\"gen1\""));

    const httplib::Result updated = http.Put("/api/v1/b/main/pages/gen1", [&] {httplib::Headers h = this->authorized(); h.emplace("If-Match", "1"); return h;}(), R"({"data":{"title":"U"}})", "application/json; charset=utf-8");

    ASSERT_TRUE(updated);
    EXPECT_EQ(updated->status, 200);

    const httplib::Result stale = http.Put("/api/v1/b/main/pages/gen1", [&] {httplib::Headers h = this->authorized(); h.emplace("If-Match", "1"); return h;}(), R"({"data":{}})", "application/json");

    ASSERT_TRUE(stale);
    EXPECT_EQ(stale->status, 409);
    EXPECT_TRUE(has(stale, "\"info\":{\"rev\":2}"));
}

/* ------------------------------- limits and methods ------------------------------- */

TEST_F(ServerTest, BodyAboveTheLimitIs413) {
    this->login();

    httplib::Client http = this->client();
    const httplib::Result result = http.Post("/api/v1/b/main/pages", this->authorized(), "{\"data\":{\"t\":\"" + std::string(5000, 'x') + "\"}}", "application/json");

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 413);
    EXPECT_TRUE(has(result, "server.payload_too_large"));
}

TEST_F(ServerTest, NotJsonIs415) {
    this->login();

    httplib::Client http = this->client();
    const httplib::Result text = http.Post("/api/v1/b/main/pages", this->authorized(), R"({"data":{}})", "text/plain");
    const httplib::Result form = http.Post("/api/v1/b/main/pages", this->authorized(), "a=b", "application/x-www-form-urlencoded");

    ASSERT_TRUE(text);
    ASSERT_TRUE(form);
    EXPECT_EQ(text->status, 415);
    EXPECT_EQ(form->status, 415);
    EXPECT_TRUE(has(text, "server.unsupported_media"));
}

TEST_F(ServerTest, OptionsAndHeadAreRefused) {
    this->login();

    httplib::Client http = this->client();
    const httplib::Result options = http.Options("/api/v1/session", this->authorized());
    const httplib::Result head = http.Head("/api/v1/session", this->authorized());

    ASSERT_TRUE(options);
    ASSERT_TRUE(head);
    EXPECT_EQ(options->status, 405);
    EXPECT_NE(options->get_header_value("Allow").find("GET"), std::string::npos);
    EXPECT_EQ(head->status, 405);
    EXPECT_TRUE(options->get_header_value("Access-Control-Allow-Origin").empty()); // no CORS
}

TEST_F(ServerTest, UnknownRouteIsAJson404) {
    this->login();

    httplib::Client http = this->client();
    const httplib::Result result = http.Get("/api/v1/nothing/here/at/all", this->authorized());

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 404);
    EXPECT_TRUE(has(result, "server.not_found"));
}

TEST_F(ServerTest, BadPercentEscapeIs400) {
    this->login();

    httplib::Client http = this->client();
    const httplib::Result result = http.Get("/api/v1/b/main/pages/%zz", this->authorized());

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 400);
}

TEST_F(ServerTest, EncodedSlashDoesNotSplitTheSegment) {
    this->login();

    httplib::Client http = this->client();
    const httplib::Result result = http.Get("/api/v1/b/main/pages/a%2Fb", this->authorized());

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 400); // one segment "a/b": refused by the id rule, not routed as /pages/a/b
}

/* ------------------------------- headers ------------------------------- */

TEST_F(ServerTest, SecurityHeadersOnEveryAnswer) {
    this->login();

    httplib::Client http = this->client();
    const httplib::Result ok = http.Get("/api/v1/session", this->authorized());
    const httplib::Result refused = http.Get("/api/v1/session");

    ASSERT_TRUE(ok);
    ASSERT_TRUE(refused);
    for (const httplib::Result* result: {&ok, &refused}) {
        const std::string csp = (*result)->get_header_value("Content-Security-Policy");

        EXPECT_NE(csp.find("default-src 'self'"), std::string::npos);
        EXPECT_NE(csp.find("frame-ancestors 'none'"), std::string::npos);
        EXPECT_NE(csp.find("object-src 'none'"), std::string::npos);
        EXPECT_EQ(csp.find("unsafe"), std::string::npos);
        EXPECT_EQ((*result)->get_header_value("X-Content-Type-Options"), "nosniff");
        EXPECT_EQ((*result)->get_header_value("X-Frame-Options"), "DENY");
        EXPECT_EQ((*result)->get_header_value("Referrer-Policy"), "no-referrer");
        EXPECT_EQ((*result)->get_header_value("Cache-Control"), "no-store");
        EXPECT_TRUE((*result)->get_header_value("Access-Control-Allow-Origin").empty());
    }
}

/* ------------------------------- assets ------------------------------- */

TEST_F(ServerTest, FallbackServesTheAssetsOutsideTheApi) {
    this->_server->stop();
    this->_server->setFallback([](const xnote::server::Request& request) {
        xnote::server::Response response;

        response.contentType = "text/html";
        response.body = "asset:" + request.path;
        return response;
    });
    this->_server->start();
    this->login();

    httplib::Client http = this->client();
    const httplib::Result page = http.Get("/index.html", this->authorized());
    const httplib::Result api = http.Get("/api/v1/nothing", this->authorized());
    const httplib::Result post = http.Post("/index.html", this->authorized(), "{}", "application/json");

    ASSERT_TRUE(page);
    ASSERT_TRUE(api);
    ASSERT_TRUE(post);
    EXPECT_EQ(page->body, "asset:/index.html");
    EXPECT_EQ(page->get_header_value("Content-Type"), "text/html");
    EXPECT_EQ(api->status, 404); // never the fallback under /api
    EXPECT_TRUE(has(api, "server.not_found"));
    EXPECT_EQ(post->status, 404);
}

TEST_F(ServerTest, NoFallbackMeansA404) {
    this->login();

    httplib::Client http = this->client();
    const httplib::Result page = http.Get("/index.html", this->authorized());

    ASSERT_TRUE(page);
    EXPECT_EQ(page->status, 404);
}

/* ------------------------------- events ------------------------------- */

namespace {

// A reader of /api/v1/events on its own thread: what arrived, and a wait for a text
class Listener {
    private:
        std::mutex _lock;
        std::condition_variable _wake;
        std::string _received;
        std::thread _thread;
        int _status = 0;
        bool _done = false;

    public:
        Listener(const std::uint16_t port, const httplib::Headers& headers)
        {
            this->_thread = std::thread([this, port, headers]() {
                httplib::Client http("127.0.0.1", port);

                http.set_read_timeout(20);

                const httplib::Result result = http.Get("/api/v1/events", headers, [this](const char* data, std::size_t length) {
                    std::lock_guard lock(this->_lock);

                    this->_received.append(data, length);
                    this->_wake.notify_all();
                    return true;
                });

                std::lock_guard lock(this->_lock);

                this->_status = result ? result->status : -1;
                this->_done = true;
                this->_wake.notify_all();
            });
        }

        bool waitFor(const std::string& text, const std::chrono::seconds timeout = std::chrono::seconds(5))
        {
            std::unique_lock<std::mutex> lock(this->_lock);

            return this->_wake.wait_for(lock, timeout, [&]() {return this->_received.find(text) != std::string::npos || this->_done;}) && this->_received.find(text) != std::string::npos;
        }

        bool waitDone(const std::chrono::seconds timeout = std::chrono::seconds(8))
        {
            std::unique_lock<std::mutex> lock(this->_lock);

            return this->_wake.wait_for(lock, timeout, [&]() {return this->_done;});
        }

        int status(void)           {std::lock_guard lock(this->_lock); return this->_status;};
        std::string received(void) {std::lock_guard lock(this->_lock); return this->_received;};
        void join(void)            {if (this->_thread.joinable()) this->_thread.join();};
        ~Listener()                {this->join();};
};

} // namespace

TEST_F(ServerTest, EventsNeedTheSession) {
    httplib::Client http = this->client();
    const httplib::Result result = http.Get("/api/v1/events");

    ASSERT_TRUE(result);
    EXPECT_EQ(result->status, 401);
}

TEST_F(ServerTest, EventStreamCarriesTheChangesOfTheBases) {
    this->login();

    Listener listener(this->_server->getPort(), this->authorized());

    ASSERT_TRUE(listener.waitFor(": ready"));
    httplib::Client http = this->client();

    ASSERT_TRUE(http.Post("/api/v1/b/main/pages", this->authorized(), R"({"data":{"title":"T"}})", "application/json"));
    EXPECT_TRUE(listener.waitFor("event: change"));
    EXPECT_TRUE(listener.waitFor("\"op\":\"create\""));
    this->_server->publish("ping", "{}");
    EXPECT_TRUE(listener.waitFor("event: ping"));
    this->_server->stop(); // ends the stream
    EXPECT_TRUE(listener.waitDone());
    listener.join();
}

TEST_F(ServerTest, TooManyStreamsIs503) {
    this->login();

    Listener first(this->_server->getPort(), this->authorized());

    ASSERT_TRUE(first.waitFor(": ready"));

    httplib::Client http = this->client();
    const httplib::Result second = http.Get("/api/v1/events", this->authorized());

    ASSERT_TRUE(second);
    EXPECT_EQ(second->status, 503);
    EXPECT_TRUE(has(second, "server.too_many_streams"));
    this->_server->stop();
    EXPECT_TRUE(first.waitDone());
    first.join();
}

TEST_F(ServerTest, StopWithAnOpenStreamReturns) {
    this->login();

    Listener listener(this->_server->getPort(), this->authorized());

    ASSERT_TRUE(listener.waitFor(": ready"));

    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

    this->_server->stop();
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(5));
    listener.join();
}
