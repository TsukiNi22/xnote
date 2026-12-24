/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Tunnel.cpp

File Description:
##  Unit tests of the server mode: pairing, sealed requests, replay, events, revocation, the listener on loopback
\**************************************************************/

#include "xnote/server/e2e/Remote.hpp"
#include "xnote/server/e2e/Invite.hpp"
#include "xnote/core/json/Doc.hpp"
#include "xnote/crypto/Random.hpp"
#include "tools/ExpectCode.hpp"
#include <gtest/gtest.h>
#include <functional>
#include <httplib.h>
#include <optional>
#include <cstdint>
#include <string>

namespace e2e = xnote::server::e2e;

namespace {

// The side of the page, with the same primitives
struct Client {
    std::string sid = std::string(e2e::SESSION_SIZE, '\x21');
    std::string name = "Hazel (phone)";
    xnote::crypto::SecureBuffer scalar = xnote::crypto::random::secret(e2e::POINT_SIZE);
    e2e::Point share = {};
    std::string id;
    std::string tag; // Ta
    e2e::LinkKeys keys; // seen from the server: receive = what the client seals with
    std::uint64_t sequence = 0;

    explicit Client(const std::string& code)
    {
        std::string normalized = code;

        normalized.erase(4, 1);
        this->share = e2e::pake_share(this->scalar.span(), e2e::pake_generator(e2e::as_bytes(normalized), e2e::PAIR_CI, this->sid));
    }

    // false: the server did not prove it knows the code
    bool accept(const e2e::Offer& offer)
    {
        const std::optional<xnote::crypto::SecureBuffer> secret = e2e::pake_secret(this->scalar.span(), offer.share);

        if (!secret) return false;

        const xnote::crypto::SecureBuffer isk = e2e::pake_key(this->sid, secret->span(), this->share, this->name, offer.share, e2e::PAIR_SERVER);

        this->id = offer.id;
        this->tag = e2e::pake_tag(isk.span(), this->sid, this->share, this->name);
        this->keys = e2e::link_keys(isk.span());
        return offer.tag == e2e::pake_tag(isk.span(), this->sid, offer.share, e2e::PAIR_SERVER);
    }

    std::string request(const std::string& method, const std::string& path, const std::string& body = {})
    {
        const std::string head = "{\"seq\":" + std::to_string(++this->sequence) + ",\"method\":\"" + method + "\",\"path\":\"" + path + "\"}\n";

        return e2e::seal(this->keys.receive.span(), "xnote req\n" + this->id, head + body);
    }

    std::string answer(const std::string& wire) const
    {
        const std::optional<xnote::crypto::SecureBuffer> plain = e2e::open(this->keys.send.span(), "xnote res\n" + this->id + "\n" + std::to_string(this->sequence), wire);

        return plain ? std::string(e2e::as_text(plain->span())) : std::string("not authentic");
    }
};

void pair(e2e::Pairing& pairing, Client& client)
{
    const e2e::Offer offer = pairing.start(client.sid, client.share, client.name);

    ASSERT_TRUE(client.accept(offer));
    pairing.finish(client.id, client.tag);
}

// echoes what reached it
xnote::server::Response echo(xnote::server::Request& request)
{
    xnote::server::Response response;

    response.contentType = "text/plain";
    response.body = request.path + "|" + (request.query.contains("q") ? request.query.at("q") : "") + "|" + request.body + "|" + (request.secret ? "secret" : "plain") + "|" + (request.remote ? "remote" : "local");
    return response;
}

} // namespace

TEST(Pairing, TheRightCodeMakesADevice) {
    e2e::Pairing pairing;
    const std::string code = pairing.getCode();
    Client client(code);

    ASSERT_EQ(code.size(), e2e::CODE_SIZE + 1);
    pair(pairing, client);
    ASSERT_EQ(pairing.list().size(), 1U);
    EXPECT_EQ(pairing.list().front().name, "Hazel (phone)");
    EXPECT_NE(pairing.getCode(), code); // one code, one device
    EXPECT_TRUE(pairing.remove(client.id));
    EXPECT_FALSE(pairing.remove(client.id));
    EXPECT_TRUE(pairing.list().empty());
}

TEST(Pairing, AWrongCodeIsRefusedAndTheAttemptsAreBounded) {
    e2e::Pairing pairing;
    const std::string code = pairing.getCode();

    for (std::size_t i = 0; i < e2e::ATTEMPT_MAX; ++i) {
        Client client("0000-0000");
        const e2e::Offer offer = pairing.start(client.sid, client.share, client.name);

        EXPECT_FALSE(client.accept(offer));
        tests::tools::expectCode([&]() { pairing.finish(client.id, client.tag); }, utils::exception::ExternalCode::ServerPairingFailed);
        tests::tools::expectCode([&]() { pairing.finish(client.id, client.tag); }, utils::exception::ExternalCode::ServerPairingFailed); // one try
    }
    EXPECT_NE(pairing.getCode(), code);
    EXPECT_TRUE(pairing.list().empty());
}

TEST(Pairing, AtMostEightDevices) {
    e2e::Pairing pairing;

    for (std::size_t i = 0; i < e2e::DEVICE_MAX; ++i) {
        Client client(pairing.getCode());

        pair(pairing, client);
    }
    Client client(pairing.getCode());

    tests::tools::expectCode([&]() { (void)pairing.start(client.sid, client.share, client.name); }, utils::exception::ExternalCode::ServerDeviceLimit);
}

TEST(Tunnel, CarriesARequestAndItsAnswer) {
    e2e::Pairing pairing;
    const e2e::Tunnel tunnel(pairing, {}, echo);
    Client client(pairing.getCode());

    pair(pairing, client);

    const std::string wire = client.request("POST", "/api/v1/b/main/pages?q=a%20b", "{\"title\":\"x\"}");
    const std::string answer = client.answer(tunnel.exchange(client.id, wire));

    EXPECT_NE(answer.find("\"status\":200"), std::string::npos);
    EXPECT_NE(answer.find("\n/api/v1/b/main/pages|a b|{\"title\":\"x\"}|plain|remote"), std::string::npos);
    tests::tools::expectCode([&]() { (void)tunnel.exchange(client.id, wire); }, utils::exception::ExternalCode::ServerBadFrame); // replayed
    tests::tools::expectCode([&]() { (void)tunnel.exchange("0000000000000000", wire); }, utils::exception::ExternalCode::ServerUnknownDevice);
    tests::tools::expectCode([&]() { (void)tunnel.exchange(client.id, "garbage"); }, utils::exception::ExternalCode::ServerBadFrame);
}

TEST(Tunnel, APassphraseOnlyReachesTheSecureBuffer) {
    e2e::Pairing pairing;
    const e2e::Tunnel tunnel(pairing, {}, echo);
    Client client(pairing.getCode());

    pair(pairing, client);

    const std::string answer = client.answer(tunnel.exchange(client.id, client.request("POST", "/api/v1/bases/main/unlock", "fake passphrase")));

    EXPECT_NE(answer.find("\n/api/v1/bases/main/unlock|||secret|remote"), std::string::npos);
}

TEST(Tunnel, ThePairingAndTheTunnelAreNotReachableFromInside) {
    e2e::Pairing pairing;
    const e2e::Tunnel tunnel(pairing, {}, echo);
    Client client(pairing.getCode());

    pair(pairing, client);
    for (const std::string path: {"/api/v1/pair/start", "/api/v1/e2e", "/api/v1/e2e/events", "/index.html"})
        tests::tools::expectCode([&]() { (void)tunnel.exchange(client.id, client.request("GET", path)); }, utils::exception::ExternalCode::ServerBadFrame);
}

TEST(Tunnel, WhatActsOnTheHostIsRefusedToADevice) {
    e2e::Pairing pairing;
    const e2e::Tunnel tunnel(pairing, {}, echo);
    Client client(pairing.getCode());

    pair(pairing, client);
    const std::pair<std::string, std::string> refused[] = {{"POST", "/api/v1/install"}, {"POST", "/api/v1/install/check"},
        {"POST", "/api/v1/jobs/j1/launch"}, {"POST", "/api/v1/bases/scan"}, {"GET", "/api/v1/mcp"}, {"PUT", "/api/v1/mcp"}};

    for (const auto& [method, path]: refused) {
        const std::string answer = client.answer(tunnel.exchange(client.id, client.request(method, path, method == "GET" ? "" : "{}")));

        EXPECT_NE(answer.find("\"status\":403"), std::string::npos) << method << " " << path;
        EXPECT_EQ(answer.find("|remote"), std::string::npos) << method << " " << path; // never dispatched
    }
}

TEST(Tunnel, DeviceLinkRemoval) {
    e2e::Pairing pairing;
    const xnote::server::ServerConfig config;
    const e2e::Tunnel tunnel(pairing, config, echo);
    Client first(pairing.getCode());

    pair(pairing, first);

    Client second(pairing.getCode());

    pair(pairing, second);

    const std::string other = first.answer(tunnel.exchange(first.id, first.request("DELETE", "/api/v1/devices/" + second.id)));

    EXPECT_NE(other.find("server.local_only"), std::string::npos);

    const std::string own = second.answer(tunnel.exchange(second.id, second.request("DELETE", "/api/v1/devices/" + second.id)));

    EXPECT_NE(own.find("\"status\":200"), std::string::npos); // what the page does as it closes
}

TEST(Tunnel, TheRightsOfADeviceAreReadLive) {
    e2e::Pairing pairing;
    std::function<bool(const xnote::server::Right)> granted;
    const e2e::Tunnel tunnel(pairing, {}, [&granted](xnote::server::Request& request) {
        granted = request.granted;
        return echo(request);
    });
    Client client(pairing.getCode());

    pair(pairing, client);

    const std::function<std::string(const std::string&, const std::string&)> send = [&](const std::string& method, const std::string& path) {
        return client.answer(tunnel.exchange(client.id, client.request(method, path, "{}")));
    };

    EXPECT_NE(send("POST", "/api/v1/install").find("server.right_tools"), std::string::npos); // none by default
    EXPECT_FALSE(pairing.list().front().rights.tools);
    EXPECT_FALSE(pairing.list().front().rights.route);
    EXPECT_TRUE(pairing.setRights(client.id, {true, false}));
    EXPECT_FALSE(pairing.setRights("0000000000000000", {true, true}));
    EXPECT_NE(send("POST", "/api/v1/jobs/j1/launch").find("\"status\":200"), std::string::npos);
    ASSERT_TRUE(granted);
    EXPECT_TRUE(granted(xnote::server::Right::Tools));
    EXPECT_FALSE(granted(xnote::server::Right::Route));
    // whatever the rights: never a device
    EXPECT_NE(send("PUT", "/api/v1/devices/" + client.id).find("server.local_only"), std::string::npos);
    EXPECT_NE(send("GET", "/api/v1/mcp").find("server.local_only"), std::string::npos);
    EXPECT_NE(send("POST", "/api/v1/bases/scan").find("server.local_only"), std::string::npos);
    EXPECT_TRUE(pairing.setRights(client.id, {false, false}));
    EXPECT_FALSE(granted(xnote::server::Right::Tools)); // taken back at once
    EXPECT_TRUE(pairing.setRights(client.id, {true, true}));
    EXPECT_TRUE(pairing.remove(client.id));
    EXPECT_FALSE(granted(xnote::server::Right::Tools)); // nothing left to a revoked device
}

TEST(Pairing, TheRightsChosenForTheNextDeviceAreUsedOnce) {
    e2e::Pairing pairing;

    pairing.setNextRights({false, true});

    Client first(pairing.getCode());

    pair(pairing, first);

    Client second(pairing.getCode());

    pair(pairing, second);
    ASSERT_EQ(pairing.list().size(), 2U);
    EXPECT_TRUE(pairing.list().front().rights.route);
    EXPECT_FALSE(pairing.list().front().rights.tools);
    EXPECT_FALSE(pairing.list().back().rights.route);
    EXPECT_FALSE(pairing.getNextRights().route);
}

TEST(Tunnel, EventsAreSealedAndStopAtRevocation) {
    e2e::Pairing pairing;
    const e2e::Tunnel tunnel(pairing, {}, echo);
    Client client(pairing.getCode());

    pair(pairing, client);

    const std::string proof = e2e::seal(client.keys.receive.span(), "xnote events\n" + client.id, "{\"seq\":1}");
    const e2e::Sealer sealer = tunnel.openEvents(client.id, proof);
    const std::optional<std::string> frame = sealer("event: wipe\ndata: {}\n\n");

    ASSERT_TRUE(frame.has_value());
    ASSERT_TRUE(frame->starts_with("data: ") && frame->ends_with("\n\n"));

    const std::optional<std::string> wire = e2e::from_base64(frame->substr(6, frame->size() - 8));

    ASSERT_TRUE(wire.has_value());

    const std::optional<xnote::crypto::SecureBuffer> plain = e2e::open(client.keys.send.span(), "xnote event\n" + client.id + "\n1\n0", *wire);

    ASSERT_TRUE(plain.has_value());
    EXPECT_EQ(e2e::as_text(plain->span()), "event: wipe\ndata: {}\n\n");
    tests::tools::expectCode([&]() { (void)tunnel.openEvents(client.id, proof); }, utils::exception::ExternalCode::ServerBadFrame);
    EXPECT_TRUE(pairing.remove(client.id));
    EXPECT_FALSE(sealer("x").has_value());
}

TEST(Remote, ServesNothingButThePageAndThePairingUntilPaired) {
    e2e::Remote remote({}, echo);

    remote.setAssets([](const xnote::server::Request& request) {
        xnote::server::Response response;

        response.contentType = "text/plain";
        response.body = "asset " + request.path;
        return response;
    });
    remote.start("127.0.0.1", 0);

    httplib::Client http("127.0.0.1", remote.getPort());
    const std::string origin = "http://127.0.0.1:" + std::to_string(remote.getPort());
    const httplib::Result page = http.Get("/index.html");
    const httplib::Result api = http.Get("/api/v1/session");
    const httplib::Result write = http.Post("/api/v1/b/main/pages", {{"Origin", origin}}, "{}", "application/json");
    const httplib::Result foreign = http.Post("/api/v1/pair/start", {{"Origin", "http://evil.example"}}, "{}", "application/json");
    const httplib::Result rebound = http.Get("/index.html", httplib::Headers{{"Host", "evil.example"}});

    ASSERT_TRUE(page && api && write && foreign && rebound);
    EXPECT_EQ(page->body, "asset /index.html");
    EXPECT_TRUE(page->has_header("Content-Security-Policy"));
    EXPECT_EQ(api->status, 401);
    EXPECT_EQ(write->status, 401);
    EXPECT_EQ(foreign->status, 403);
    EXPECT_EQ(rebound->status, 403);
    EXPECT_EQ(remote.getUrl(), origin + "/");
    remote.revoke();

    const httplib::Result after = http.Get("/index.html");

    ASSERT_TRUE(after);
    EXPECT_EQ(after->status, 401);
    remote.stop();
    EXPECT_TRUE(remote.getUrl().empty());
}

TEST(Remote, PairsAndTunnelsOverHttp) {
    e2e::Remote remote({}, echo);

    remote.start("127.0.0.1", 0);

    httplib::Client http("127.0.0.1", remote.getPort());
    const httplib::Headers headers = {{"Origin", "http://127.0.0.1:" + std::to_string(remote.getPort())}};
    Client client(remote.getPairing().getCode());
    const httplib::Result start = http.Post("/api/v1/pair/start", headers, "{\"sid\":\"" + e2e::to_base64(client.sid) + "\",\"share\":\"" + e2e::to_base64(e2e::as_text(client.share)) + "\",\"name\":\"" + client.name + "\"}", "application/json");

    ASSERT_TRUE(start);
    ASSERT_EQ(start->status, 200);

    const std::optional<xnote::json::Doc> doc = xnote::json::Doc::parse(start->body);

    ASSERT_TRUE(doc.has_value());

    const std::string share = e2e::from_base64(xnote::json::Doc::text(doc->root(), "share").value_or("")).value_or("");
    e2e::Offer offer;

    ASSERT_EQ(share.size(), e2e::POINT_SIZE);
    offer.id = xnote::json::Doc::text(doc->root(), "id").value_or("");
    offer.tag = e2e::from_base64(xnote::json::Doc::text(doc->root(), "tag").value_or("")).value_or("");
    for (std::size_t i = 0; i < offer.share.size(); ++i)
        offer.share[i] = static_cast<std::uint8_t>(share[i]);
    ASSERT_TRUE(client.accept(offer));

    const httplib::Result finish = http.Post("/api/v1/pair/finish", headers, "{\"id\":\"" + client.id + "\",\"tag\":\"" + e2e::to_base64(client.tag) + "\"}", "application/json");

    ASSERT_TRUE(finish);
    ASSERT_EQ(finish->status, 204);

    const httplib::Result sealed = http.Post("/api/v1/e2e", headers, "{\"d\":\"" + client.id + "\",\"e2e\":\"" + e2e::to_base64(client.request("GET", "/api/v1/session")) + "\"}", "application/json");

    ASSERT_TRUE(sealed);
    ASSERT_EQ(sealed->status, 200);

    const std::optional<xnote::json::Doc> body = xnote::json::Doc::parse(sealed->body);

    ASSERT_TRUE(body.has_value());

    const std::string answer = client.answer(e2e::from_base64(xnote::json::Doc::text(body->root(), "e2e").value_or("")).value_or(""));

    EXPECT_NE(answer.find("\n/api/v1/session|||plain|remote"), std::string::npos);
    remote.stop();
}

TEST(Invite, TheCodeIsInTheFragment) {
    const std::string plain = e2e::invite_text("http://192.0.2.7:8080/", "ABCD-EF23", false);
    const std::string drawn = e2e::invite_text("http://192.0.2.7:8080/", "ABCD-EF23", true);

    EXPECT_NE(plain.find("ABCD-EF23"), std::string::npos);
    EXPECT_EQ(plain.find("\x1b"), std::string::npos);
    EXPECT_GT(drawn.size(), plain.size());
}
