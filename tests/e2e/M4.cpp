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
##  @file M4.cpp

File Description:
##  End to end tests of the M4 integration on the real binary: the 4.A routes, the tables, the blobs, the graph, the history, the
##  trash and the purge job, on an Open base and on a sealed one
\**************************************************************/

#define _Manip
#include <utils/utils.hpp>
#include "E2e.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <iterator>
#include <thread>
#include <chrono>
#include <string>

using tests::e2e::E2eTest;
using tests::e2e::has;
using tests::e2e::revOf;

namespace {

const std::string PNG = std::string("\x89PNG\r\n\x1a\n", 8) + std::string("\0\0\0\rIHDR\0\0\0\1\0\0\0\1\x08\x06\0\0\0\x1f\x15\xc4\x89", 25);

class M4E2e: public E2eTest {
    protected:
        std::string _b = "notebook"; // the id of the base under test
        const std::string _author = R"("author":"Ana Example")";

        std::string path(const std::string& tail) const {return "/api/v1/b/" + this->_b + tail;};

        // The Open base of the command line (id notebook)
        void startOpen(void)
        {
            ASSERT_NO_FATAL_FAILURE(this->launch({(this->_dir / "base").string()}));
            ASSERT_NO_FATAL_FAILURE(this->login());
        }

        // One write: the status is checked, the answer returned
        std::string write(const std::string& method, const std::string& target, const std::string& body, const int status, const std::string& ifMatch = "")
        {
            const httplib::Result result = this->send(method, this->path(target), body, ifMatch);

            EXPECT_TRUE(result) << target;
            if (!result) return {};
            EXPECT_EQ(result->status, status) << target << " " << result->body;
            return result->body;
        }

        std::string read(const std::string& target, const int status = 200)
        {
            const httplib::Result result = this->send("GET", this->path(target));

            EXPECT_TRUE(result) << target;
            if (!result) return {};
            EXPECT_EQ(result->status, status) << target << " " << result->body;
            return result->body;
        }

        // The M4 routes in the order a user meets them
        void routes(void)
        {
            // Pages, tasks, journal, calendar and backlinks (4.A)
            const std::string page = this->write("POST", "/pages", "{" + this->_author + R"(,"id":"p1","data":{"title":"First page","body":"v1 text"}})", 201);
            const std::uint64_t rev1 = revOf(page);
            const std::string second = this->write("PUT", "/pages/p1", "{" + this->_author + R"(,"data":{"title":"First page","body":"v2 text"}})", 200, std::to_string(rev1));

            this->write("POST", "/tasks", "{" + this->_author + R"(,"id":"t1","data":{"title":"Task example","due":"2026-12-10"}})", 201);
            this->write("POST", "/journal", "{" + this->_author + R"(,"id":"2026-12-05","data":{"date":"2026-12-05","body":"seen [[p1]]"}})", 201);
            EXPECT_TRUE(has(this->send("GET", this->path("/tasks?state=open&today=2026-12-05")), "\"t1\""));
            EXPECT_TRUE(has(this->send("GET", this->path("/calendar?from=2026-12-01&to=2026-12-31")), "\"t1\""));
            EXPECT_TRUE(has(this->send("GET", this->path("/pages/p1/backlinks")), "\"journal\""));
            this->read("/settings/content");

            // The reserved names are not generic kinds
            this->read("/settings", 400);
            this->write("POST", "/settings", "{" + this->_author + R"(,"data":{"x":1}})", 400);

            // Tables: the table, a row, the query of the rows
            this->write("POST", "/tables", "{" + this->_author + R"(,"id":"things","data":{"name":{"en":"Things"},"columns":[{"id":"name","name":{"en":"Name"},"type":"text"}],"views":[{"id":"all","name":{"en":"All"},"type":"table","filters":[],"sorts":[]}]}})", 201);
            this->write("POST", "/rows", "{" + this->_author + R"(,"id":"things.r1","data":{"table":"things","cells":{"name":"Row one"}}})", 201);
            EXPECT_TRUE(has(this->send("GET", this->path("/tables/things/rows")), "Row one"));

            // Blobs: an upload, the usage that carries the duress flag
            httplib::Client http = this->client();
            const httplib::Result uploaded = http.Post(this->path("/blobs"), this->headers(), PNG, "image/png");

            ASSERT_TRUE(uploaded);
            EXPECT_EQ(uploaded->status, 201) << uploaded->body;

            const std::string blob = uploaded->body.substr(uploaded->body.find("\"id\":\"") + 6, 32);
            const std::string usage = this->read("/blobs/usage");

            EXPECT_TRUE(usage.find("\"count\":1") != std::string::npos && usage.find("\"duress\":false") != std::string::npos) << usage;

            // Graph, history, revert
            const std::string graph = this->read("/graph");

            EXPECT_TRUE(graph.find("\"nodes\"") != std::string::npos && graph.find("p1") != std::string::npos) << graph;
            EXPECT_TRUE(has(this->send("GET", this->path("/pages/p1/history")), "\"rev\":2"));
            this->read("/pages/p1/history/1");
            this->read("/pages/p1/history/99", 404);
            this->write("POST", "/pages/p1/revert", "{" + this->_author + R"(,"rev":1})", 200, std::to_string(revOf(second)));
            EXPECT_TRUE(has(this->send("GET", this->path("/pages/p1")), "v1 text"));

            // Trash and restore
            const std::string current = this->read("/pages/p1");
            const std::string deleted = this->write("DELETE", "/pages/p1", "", 200, std::to_string(revOf(current)));

            EXPECT_TRUE(has(this->send("GET", this->path("/trash")), "\"p1\""));
            this->write("POST", "/pages/p1/revert", "{" + this->_author + "}", 200, std::to_string(revOf(deleted)));
            EXPECT_TRUE(has(this->send("GET", this->path("/pages/p1")), "v1 text"));

            // Purge: the plan, then the job; its last state is read at GET /purge
            this->write("POST", "/purge/plan", "{" + this->_author + R"(,"keep":1})", 200);
            this->write("POST", "/purge", "{" + this->_author + R"(,"keep":1})", 202);

            std::string last;

            for (int turn = 0; turn < 150; turn++) {
                last = this->read("/purge");
                if (last.find("\"state\":\"running\"") == std::string::npos) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            EXPECT_TRUE(last.find("\"state\":\"done\"") != std::string::npos && last.find("\"blobs\":") != std::string::npos) << last;
            EXPECT_EQ(this->send("GET", this->path("/blobs/" + blob))->status, 200); // a fresh blob is inside the grace of the sweep

            // The listing of the bases never tells the duress, before or after the unlock
            const httplib::Result bases = this->send("GET", "/api/v1/bases");

            ASSERT_TRUE(bases);
            EXPECT_EQ(bases->body.find("duress"), std::string::npos) << bases->body;
        }
};

} // namespace

TEST_F(M4E2e, TheM4RoutesRunOnTheRealBinaryWithAnOpenBase) {
    ASSERT_NO_FATAL_FAILURE(this->startOpen());
    ASSERT_NO_FATAL_FAILURE(this->routes());
}
