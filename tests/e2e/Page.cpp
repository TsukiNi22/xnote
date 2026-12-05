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
##  @file Page.cpp

File Description:
##  End to end: the real xnote binary on a temporary base, a Notebook page created, read, edited, listed and deleted through the API
\**************************************************************/

#include "E2e.hpp"
#include <gtest/gtest.h>

using tests::e2e::E2eTest;
using tests::e2e::Listener;
using tests::e2e::has;
using tests::e2e::revOf;

/* ------------------------------- a page through the API ------------------------------- */

TEST_F(E2eTest, PageCreateReadEditListDelete) {
    const std::string pages = "/api/v1/b/notebook/pages";

    ASSERT_NO_FATAL_FAILURE(this->launch({(this->_dir / "base").string()}));
    ASSERT_NO_FATAL_FAILURE(this->login());

    // The session and the base of the install
    const httplib::Result session = this->send("GET", "/api/v1/session");

    ASSERT_TRUE(session);
    EXPECT_EQ(session->status, 200);
    EXPECT_TRUE(has(session, XNOTE_VERSION));

    const httplib::Result bases = this->send("GET", "/api/v1/bases");

    ASSERT_TRUE(bases);
    EXPECT_TRUE(has(bases, "\"id\":\"notebook\""));

    // The event stream is open before the first write
    Listener events(this->_port, this->headers());

    ASSERT_TRUE(events.waitFor(": ready"));

    // Create: validated by the Notebook, the id given by the client is kept
    const httplib::Result refused = this->send("POST", pages, R"({"author":"Ana Example","id":"e2e-page","data":{}})");

    ASSERT_TRUE(refused);
    EXPECT_EQ(refused->status, 400);
    EXPECT_TRUE(has(refused, "notebook.invalid"));

    const httplib::Result created = this->send("POST", pages, R"({"author":"Ana Example","id":"e2e-page","data":{"title":"End to end","body":"first text"}})");

    ASSERT_TRUE(created);
    ASSERT_EQ(created->status, 201) << created->body;
    EXPECT_TRUE(has(created, "\"id\":\"e2e-page\""));
    EXPECT_TRUE(events.waitFor("event: change"));
    EXPECT_TRUE(events.waitFor("\"op\":\"create\""));
    EXPECT_TRUE(events.waitFor("\"id\":\"e2e-page\""));

    // Read
    const httplib::Result read = this->send("GET", pages + "/e2e-page");

    ASSERT_TRUE(read);
    EXPECT_EQ(read->status, 200);
    EXPECT_TRUE(has(read, "first text"));

    // Edit with the revision read; a second edit with the same revision is stale
    const std::uint64_t rev = revOf(created->body);
    const httplib::Result edited = this->send("PUT", pages + "/e2e-page", R"({"author":"Ana Example","data":{"title":"End to end","body":"second text"}})", std::to_string(rev));

    ASSERT_TRUE(edited);
    ASSERT_EQ(edited->status, 200) << edited->body;
    EXPECT_EQ(revOf(edited->body), rev + 1);
    EXPECT_TRUE(events.waitFor("\"op\":\"update\""));

    const httplib::Result stale = this->send("PUT", pages + "/e2e-page", R"({"author":"Ben Example","data":{"title":"End to end","body":"lost text"}})", std::to_string(rev));

    ASSERT_TRUE(stale);
    EXPECT_EQ(stale->status, 409);
    EXPECT_TRUE(has(stale, "storage.conflict"));
    EXPECT_TRUE(has(stale, "\"rev\":" + std::to_string(rev + 1))); // the current revision is in the answer

    const httplib::Result missing = this->send("PUT", pages + "/e2e-page", R"({"author":"Ana Example","data":{"title":"End to end"}})");

    ASSERT_TRUE(missing);
    EXPECT_EQ(missing->status, 428);

    // List
    const httplib::Result listed = this->send("GET", pages + "?limit=10");

    ASSERT_TRUE(listed);
    EXPECT_EQ(listed->status, 200);
    EXPECT_TRUE(has(listed, "second text"));
    EXPECT_FALSE(has(listed, "lost text"));

    // Delete, then it is gone
    const httplib::Result removed = this->send("DELETE", pages + "/e2e-page?author=Ana%20Example", "", std::to_string(rev + 1));

    ASSERT_TRUE(removed);
    EXPECT_EQ(removed->status, 200);
    EXPECT_TRUE(events.waitFor("\"op\":\"delete\""));

    const httplib::Result gone = this->send("GET", pages + "/e2e-page");

    ASSERT_TRUE(gone);
    EXPECT_EQ(gone->status, 404);

    const httplib::Result empty = this->send("GET", pages);

    ASSERT_TRUE(empty);
    EXPECT_FALSE(has(empty, "e2e-page"));

    // Ctrl+C: a clean stop, the status 0
    EXPECT_EQ(this->_process.stop(), 0);
}

TEST_F(E2eTest, WrittenPageSurvivesARestart) {
    const std::string folder = (this->_dir / "base").string();

    ASSERT_NO_FATAL_FAILURE(this->launch({folder}));
    ASSERT_NO_FATAL_FAILURE(this->login());

    const httplib::Result created = this->send("POST", "/api/v1/b/notebook/pages", R"({"author":"Ana Example","id":"kept","data":{"title":"Kept","body":"still here"}})");

    ASSERT_TRUE(created);
    ASSERT_EQ(created->status, 201);
    ASSERT_EQ(this->_process.stop(), 0);

    // Same folder, a new process: the base was closed cleanly, its lock released
    ASSERT_NO_FATAL_FAILURE(this->launch({folder}));
    ASSERT_NO_FATAL_FAILURE(this->login());

    const httplib::Result read = this->send("GET", "/api/v1/b/notebook/pages/kept");

    ASSERT_TRUE(read);
    EXPECT_EQ(read->status, 200);
    EXPECT_TRUE(has(read, "still here"));
}

/* ------------------------------- the UI and the demo ------------------------------- */

TEST_F(E2eTest, UiIsServedWithTheSession) {
    ASSERT_NO_FATAL_FAILURE(this->launch({(this->_dir / "base").string()}));

    httplib::Client anonymous = this->client();
    const httplib::Result locked = anonymous.Get("/api/v1/session");

    ASSERT_TRUE(locked);
    EXPECT_EQ(locked->status, 401);

    ASSERT_NO_FATAL_FAILURE(this->login());

    const httplib::Result index = this->send("GET", "/");

    ASSERT_TRUE(index);
    EXPECT_EQ(index->status, 200);
    EXPECT_NE(index->get_header_value("Content-Type").find("text/html"), std::string::npos);
    EXPECT_EQ(index->get_header_value("Content-Encoding"), "gzip");
    EXPECT_EQ(index->body.substr(0, 2), std::string("\x1f\x8b")); // the embedded pack is served as it is stored

    const httplib::Result unknown = this->send("GET", "/no-such-file.js");

    ASSERT_TRUE(unknown);
    EXPECT_EQ(unknown->status, 404);

    // The ticket is single use
    httplib::Client again = this->client();
    const httplib::Result reused = again.Get(this->_url.substr(this->_url.find("/?")));

    ASSERT_TRUE(reused);
    EXPECT_EQ(reused->status, 403);
}

TEST_F(E2eTest, DemoBaseIsFilledWithFakeData) {
    ASSERT_NO_FATAL_FAILURE(this->launch({"--demo"}));
    ASSERT_NO_FATAL_FAILURE(this->login());

    const httplib::Result pages = this->send("GET", "/api/v1/b/notebook/pages?limit=5");

    ASSERT_TRUE(pages);
    EXPECT_EQ(pages->status, 200);
    EXPECT_TRUE(has(pages, "\"title\""));
    EXPECT_FALSE(has(pages, "\"data\":[]"));

    const httplib::Result calendar = this->send("GET", "/api/v1/b/notebook/calendar?limit=5");

    ASSERT_TRUE(calendar);
    EXPECT_EQ(calendar->status, 200);
    EXPECT_FALSE(has(calendar, "\"data\":[]"));
}

TEST_F(E2eTest, WithoutBaseTheBinaryServesThePickerOfAnEmptyInstall) {
    ASSERT_NO_FATAL_FAILURE(this->launch({"--bases-dir", (this->_dir / "bases").string()}));
    ASSERT_NO_FATAL_FAILURE(this->login());

    const httplib::Result bases = this->send("GET", "/api/v1/bases");

    ASSERT_TRUE(bases);
    EXPECT_EQ(bases->status, 200);
    EXPECT_TRUE(has(bases, "\"data\":[]"));
    EXPECT_EQ(this->send("GET", "/api/v1/b/notebook/pages")->status, 404); // no base is open
    EXPECT_EQ(this->_process.stop(), 0);
}
