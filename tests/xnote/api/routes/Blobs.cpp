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
##  @file Blobs.cpp

File Description:
##  Blob routes on a real server: upload, ranged download, caching, refusals, delete
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/BlobTest.hpp"
#include "xnote/server/Server.hpp"
#include "xnote/api/Support.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/api/Api.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <httplib.h>
#include <functional>
#include <cstdint>
#include <memory>
#include <string>

using tests::blobs::Rig;

constexpr std::size_t MIB = 1024 * 1024;

/* ------------------------------- fixture ------------------------------- */

namespace {

// A real server on a real base (level 0 Open, 1 sealed), the blob routes of its service, a fake record store beside it
class BlobRoutes: public ::testing::TestWithParam<int> {
    protected:
        std::unique_ptr<Rig> _rig;
        std::unique_ptr<xnote::server::Server> _server;
        xnote::api::Api _api;
        tests::api::FakeStore _store;
        std::string _cookie;

        void SetUp(void) override
        {
            xnote::api::BaseInfo info;

            info.id = "main";
            info.level = GetParam();
            info.kind = GetParam() > 0 ? "sealed" : "open";
            this->_rig = std::make_unique<Rig>(GetParam());
            this->_rig->start();
            this->_server = std::make_unique<xnote::server::Server>();
            this->_api.install(this->_server->getRouter());
            this->_api.addBase(info, this->_store);
            this->_api.addBlobs("main", *this->_rig->service);
            this->_server->start();

            httplib::Client http = this->client();
            const std::string url = this->_server->getLaunchUrl();
            const httplib::Result result = http.Get(url.substr(url.find("/?")));

            ASSERT_TRUE(result);
            this->_cookie = result->get_header_value("Set-Cookie").substr(0, result->get_header_value("Set-Cookie").find(';'));
        }

        void TearDown(void) override
        {
            this->_server->stop();
        }

        httplib::Client client(void) const
        {
            httplib::Client http("127.0.0.1", this->_server->getPort());

            http.set_connection_timeout(2);
            http.set_read_timeout(20);
            http.set_write_timeout(20);
            return http;
        }

        httplib::Headers headers(const httplib::Headers& more = {}) const
        {
            httplib::Headers out = {{"Cookie", this->_cookie}, {"Origin", "http://127.0.0.1:" + std::to_string(this->_server->getPort())}};

            for (const std::pair<const std::string, std::string>& item: more) out.emplace(item.first, item.second);
            return out;
        }

        httplib::Result upload(const std::vector<std::uint8_t>& bytes, const std::string& type = "image/png")
        {
            httplib::Client http = this->client();

            return http.Post("/api/v1/b/main/blobs", this->headers(), std::string(bytes.begin(), bytes.end()), type);
        }

        std::string id_of(const httplib::Result& result) const
        {
            const std::size_t at = result->body.find("\"id\":\"");

            return result->body.substr(at + 6, 32);
        }
};

}

TEST_P(BlobRoutes, UploadThenDownloadWhole) {
    const std::vector<std::uint8_t> bytes = tests::blobs::png(2 * MIB + 33);
    const httplib::Result up = this->upload(bytes);

    ASSERT_TRUE(up);
    EXPECT_EQ(up->status, 201);
    EXPECT_NE(up->body.find("\"mime\":\"image/png\""), std::string::npos);
    EXPECT_NE(up->body.find("\"type\":\"image\""), std::string::npos);
    EXPECT_NE(up->body.find("\"reused\":false"), std::string::npos);

    httplib::Client http = this->client();
    const httplib::Result got = http.Get("/api/v1/b/main/blobs/" + this->id_of(up), this->headers());

    ASSERT_TRUE(got);
    EXPECT_EQ(got->status, 200);
    EXPECT_EQ(got->body, std::string(bytes.begin(), bytes.end()));
    EXPECT_EQ(got->get_header_value("Content-Type"), "image/png");
    EXPECT_EQ(got->get_header_value("Accept-Ranges"), "bytes");
    EXPECT_EQ(got->get_header_value("X-Content-Type-Options"), "nosniff");
    EXPECT_EQ(got->get_header_value("Content-Security-Policy"), "default-src 'none'; sandbox");
    EXPECT_EQ(got->get_header_value("Content-Disposition"), "inline; filename=\"blob-" + this->id_of(up) + ".png\"");
}

TEST_P(BlobRoutes, RangeAnswers206WithTheContentRange) {
    const std::vector<std::uint8_t> bytes = tests::blobs::png(3 * MIB);
    const std::string id = this->id_of(this->upload(bytes));
    httplib::Client http = this->client();
    const std::string path = "/api/v1/b/main/blobs/" + id;

    const httplib::Result middle = http.Get(path, this->headers({{"Range", "bytes=1048570-1048585"}})); // across a record edge
    ASSERT_TRUE(middle);
    EXPECT_EQ(middle->status, 206);
    EXPECT_EQ(middle->get_header_value("Content-Range"), "bytes 1048570-1048585/" + std::to_string(bytes.size()));
    EXPECT_EQ(middle->body, std::string(bytes.begin() + 1048570, bytes.begin() + 1048586));

    const httplib::Result tail = http.Get(path, this->headers({{"Range", "bytes=-100"}}));
    ASSERT_TRUE(tail);
    EXPECT_EQ(tail->status, 206);
    EXPECT_EQ(tail->body, std::string(bytes.end() - 100, bytes.end()));

    const httplib::Result open = http.Get(path, this->headers({{"Range", "bytes=3145000-"}}));
    ASSERT_TRUE(open);
    EXPECT_EQ(open->status, 206);
    EXPECT_EQ(open->body.size(), bytes.size() - 3145000);

    const httplib::Result outside = http.Get(path, this->headers({{"Range", "bytes=9999999-"}}));
    ASSERT_TRUE(outside);
    EXPECT_EQ(outside->status, 416);
    EXPECT_NE(outside->body.find("storage.blob_range"), std::string::npos);
}

TEST_P(BlobRoutes, CachingFollowsTheLevel) {
    const httplib::Result up = this->upload(tests::blobs::png(5000));
    const std::string id = this->id_of(up);
    httplib::Client http = this->client();
    const std::string path = "/api/v1/b/main/blobs/" + id;
    const httplib::Result got = http.Get(path, this->headers());

    ASSERT_TRUE(got);
    if (GetParam() == 0) {
        EXPECT_EQ(got->get_header_value("ETag"), "\"" + id + "\"");
        EXPECT_EQ(got->get_header_value("Cache-Control"), "private, no-cache");
        EXPECT_EQ(http.Get(path, this->headers({{"If-None-Match", "\"" + id + "\""}}))->status, 304);
        EXPECT_EQ(http.Get(path, this->headers({{"If-None-Match", "\"other\""}}))->status, 200);
        const httplib::Result same = http.Get(path, this->headers({{"Range", "bytes=0-9"}, {"If-Range", "\"" + id + "\""}}));

        EXPECT_EQ(same->status, 206); // a matching strong validator: the range holds
        const httplib::Result changed = http.Get(path, this->headers({{"Range", "bytes=0-9"}, {"If-Range", "\"nope\""}}));

        EXPECT_EQ(changed->status, 200); // it does not: the whole file
        EXPECT_EQ(changed->body.size(), 5000u);
    } else {
        EXPECT_FALSE(got->has_header("ETag"));
        EXPECT_FALSE(got->has_header("Last-Modified"));
        EXPECT_EQ(got->get_header_value("Cache-Control"), "no-store");
        EXPECT_EQ(http.Get(path, this->headers({{"If-None-Match", "\"" + id + "\""}}))->status, 200);
        EXPECT_EQ(http.Get(path, this->headers({{"Range", "bytes=0-9"}, {"If-Range", "\"" + id + "\""}}))->status, 200); // no validator exists: the whole file
    }
}

TEST_P(BlobRoutes, TheSameContentGivesTheSameIdWith200) {
    const std::vector<std::uint8_t> bytes = tests::blobs::png(7000);
    const httplib::Result first = this->upload(bytes);
    const httplib::Result second = this->upload(bytes);

    EXPECT_EQ(first->status, 201);
    EXPECT_EQ(second->status, 200);
    EXPECT_EQ(this->id_of(first), this->id_of(second));
    EXPECT_NE(second->body.find("\"reused\":true"), std::string::npos);
}

TEST_P(BlobRoutes, RefusedUploads) {
    const std::vector<std::uint8_t> html = {'<', 'h', 't', 'm', 'l', '>', ' ', ' ', ' ', ' '};
    const httplib::Result mime = this->upload(html, "text/html");
    httplib::Client http = this->client();

    ASSERT_TRUE(mime);
    EXPECT_EQ(mime->status, 415);
    EXPECT_NE(mime->body.find("storage.blob_mime"), std::string::npos);
    EXPECT_EQ(this->upload(tests::blobs::png(100), "video/mp4")->status, 415);
    EXPECT_EQ(this->upload({}, "image/png")->status, 415);

    const httplib::Result noOrigin = http.Post("/api/v1/b/main/blobs", httplib::Headers{{"Cookie", this->_cookie}}, "x", "image/png");

    ASSERT_TRUE(noOrigin);
    EXPECT_EQ(noOrigin->status, 403);
    const httplib::Result noCookie = http.Post("/api/v1/b/main/blobs", httplib::Headers{{"Origin", "http://127.0.0.1:" + std::to_string(this->_server->getPort())}}, "x", "image/png");

    ASSERT_TRUE(noCookie);
    EXPECT_EQ(noCookie->status, 401);
}

TEST_P(BlobRoutes, InfoUsageAndDelete) {
    const std::vector<std::uint8_t> bytes = tests::blobs::png(1234);
    const std::string id = this->id_of(this->upload(bytes));
    httplib::Client http = this->client();
    const httplib::Result info = http.Get("/api/v1/b/main/blobs/" + id + "/info", this->headers());

    ASSERT_TRUE(info);
    EXPECT_EQ(info->status, 200);
    EXPECT_NE(info->body.find("\"size\":1234"), std::string::npos);
    const httplib::Result usage = http.Get("/api/v1/b/main/blobs/usage", this->headers());

    ASSERT_TRUE(usage);
    EXPECT_NE(usage->body.find("\"count\":1,\"bytes\":1234,\"duress\":false"), std::string::npos);

    const httplib::Result gone = http.Delete("/api/v1/b/main/blobs/" + id, this->headers());

    ASSERT_TRUE(gone);
    EXPECT_EQ(gone->status, 200);
    EXPECT_EQ(http.Get("/api/v1/b/main/blobs/" + id, this->headers())->status, 404);
    EXPECT_EQ(http.Delete("/api/v1/b/main/blobs/" + id, this->headers())->status, 404);
    EXPECT_EQ(http.Get("/api/v1/b/main/blobs/not-an-id", this->headers())->status, 404);
}

TEST_P(BlobRoutes, AMediaRecordNeedsItsBlobAndTheRightType) {
    const std::string id = this->id_of(this->upload(tests::blobs::png(1000)));
    httplib::Client http = this->client();
    const std::function<httplib::Result(const std::string&, const std::string&)> create = [&](const std::string& blob, const std::string& type) {
        return http.Post("/api/v1/b/main/media", this->headers(), "{\"author\":\"Ada example\",\"data\":{\"blob\":\"" + blob + "\",\"type\":\"" + type + "\",\"title\":\"x\"}}", "application/json");
    };

    EXPECT_EQ(create(id, "image")->status, 201);
    EXPECT_EQ(create(std::string(32, '0'), "image")->status, 404); // no such blob
    const httplib::Result wrong = create(id, "video");

    EXPECT_EQ(wrong->status, 400);
    EXPECT_NE(wrong->body.find("notebook.invalid"), std::string::npos);
}

TEST_P(BlobRoutes, AnOtherBodyThanTheBlobOnesStillNeedsAContentLength) {
    httplib::Client http = this->client();
    const httplib::Result chunked = http.Post("/api/v1/b/main/pages", this->headers(), [](const std::size_t, httplib::DataSink& sink) {
        sink.write("{}", 2);
        sink.done();
        return true;
    }, "application/json");

    ASSERT_TRUE(chunked);
    EXPECT_EQ(chunked->status, 400); // httplib's limit is the blob one: a body without a length would not stop at 8 MiB
}

INSTANTIATE_TEST_SUITE_P(Levels, BlobRoutes, ::testing::Values(0, 1));
