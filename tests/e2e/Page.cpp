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

#include <gtest/gtest.h>

#ifndef XNOTE_E2E_BIN
    #error "XNOTE_E2E_BIN is defined by tests/CMakeLists.txt (path of the xnote binary)"
#endif

#include "tools/TempDir.hpp"
#include <condition_variable>
#include <system_error>
#include <string_view>
#include <filesystem>
#include <sys/wait.h>
#include <httplib.h>
#include <optional>
#include <signal.h>
#include <unistd.h>
#include <spawn.h>
#include <fcntl.h>
#include <cstdlib>
#include <cstddef>
#include <poll.h>
#include <chrono>
#include <thread>
#include <memory>
#include <string>
#include <vector>
#include <mutex>

extern char** environ;

/* ------------------------------- process ------------------------------- */

namespace {

// The binary under test, started by the test and signalled by its own pid only
class Process {
    private:
        pid_t _pid = -1;
        int _out = -1; // stdout of the child
        std::string _buffer;

    public:
        // The first line of stdout (the launch address) within the limit
        std::optional<std::string> readLine(const std::chrono::seconds timeout)
        {
            const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + timeout;

            while (true) {
                const std::size_t newline = this->_buffer.find('\n');

                if (newline != std::string::npos) {
                    const std::string line = this->_buffer.substr(0, newline);

                    this->_buffer.erase(0, newline + 1);
                    return line;
                }

                const std::chrono::milliseconds left = std::chrono::duration_cast<std::chrono::milliseconds>(end - std::chrono::steady_clock::now());
                struct pollfd wait = {this->_out, POLLIN, 0};
                char chunk[512];

                if (left.count() <= 0 || ::poll(&wait, 1, static_cast<int>(left.count())) <= 0) return std::nullopt;

                const ssize_t got = ::read(this->_out, chunk, sizeof(chunk));

                if (got <= 0) return std::nullopt; // the child ended
                this->_buffer.append(chunk, static_cast<std::size_t>(got));
            }
        }

        // SIGTERM (what a user does with Ctrl+C), then its exit status; -1 when it had to be killed
        int stop(void)
        {
            int status = 0;

            if (this->_pid <= 0) return -1;
            (void)::kill(this->_pid, SIGTERM);
            for (std::size_t i = 0; i < 200; ++i) { // 10 s
                if (::waitpid(this->_pid, &status, WNOHANG) == this->_pid) {
                    this->_pid = -1;
                    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            (void)::kill(this->_pid, SIGKILL);
            (void)::waitpid(this->_pid, &status, 0);
            this->_pid = -1;
            return -1;
        }

        bool start(const std::vector<std::string>& arguments)
        {
            std::vector<std::string> words = {XNOTE_E2E_BIN};
            std::vector<char*> argv;
            posix_spawn_file_actions_t actions;
            int fds[2] = {-1, -1};

            words.insert(words.end(), arguments.begin(), arguments.end());
            for (std::string& word: words) argv.push_back(word.data());
            argv.push_back(nullptr);
            if (::pipe(fds) != 0) return false; // xstyle: ignore LU-SYSCALL (the test drives the real binary with the POSIX calls)
            (void)::fcntl(fds[0], F_SETFD, FD_CLOEXEC);
            (void)posix_spawn_file_actions_init(&actions);
            (void)posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);
            (void)posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
            const int error = posix_spawn(&this->_pid, XNOTE_E2E_BIN, &actions, nullptr, argv.data(), environ);

            (void)posix_spawn_file_actions_destroy(&actions);
            (void)::close(fds[1]);
            if (error != 0) {
                (void)::close(fds[0]);
                this->_pid = -1;
                return false;
            }
            this->_out = fds[0];
            return true;
        }

        Process() = default;
        Process(const Process& other) = delete;
        Process& operator=(const Process& other) = delete;

        ~Process()
        {
            (void)this->stop();
            if (this->_out >= 0) (void)::close(this->_out);
        };
};

/* ------------------------------- events ------------------------------- */

// A reader of /api/v1/events on its own thread: what arrived, and a wait for a text
class Listener {
    private:
        std::mutex _lock;
        std::condition_variable _wake;
        std::string _received;
        std::thread _thread;
        bool _done = false;

    public:
        bool waitFor(const std::string& text, const std::chrono::seconds timeout = std::chrono::seconds(10))
        {
            std::unique_lock<std::mutex> lock(this->_lock);

            return this->_wake.wait_for(lock, timeout, [&]() {return this->_received.find(text) != std::string::npos || this->_done;}) && this->_received.find(text) != std::string::npos;
        }

        Listener(const std::uint16_t port, const httplib::Headers& headers)
        {
            this->_thread = std::thread([this, port, headers]() {
                httplib::Client http("127.0.0.1", port);

                http.set_read_timeout(30);
                (void)http.Get("/api/v1/events", headers, [this](const char* data, std::size_t length) {
                    std::lock_guard<std::mutex> lock(this->_lock);

                    this->_received.append(data, length);
                    this->_wake.notify_all();
                    return true;
                });

                std::lock_guard<std::mutex> lock(this->_lock);

                this->_done = true;
                this->_wake.notify_all();
            });
        };

        ~Listener() {if (this->_thread.joinable()) this->_thread.join();}; // the process is stopped before: the stream ends
};

/* ------------------------------- fixture ------------------------------- */

// The number after the first "rev": of an answer
std::uint64_t revOf(const std::string& body)
{
    const std::size_t at = body.find("\"rev\":");

    return at == std::string::npos ? 0 : std::stoull(body.substr(at + 6));
}

bool has(const httplib::Result& result, const std::string& text) // xstyle: ignore CPP-SINGLE-STATEMENT
{
    return result && result->body.find(text) != std::string::npos;
}

class E2eTest: public ::testing::Test {
    protected:
        tests::tools::TempDir _dir;
        Process _process;
        std::uint16_t _port = 0;
        std::string _cookie;
        std::string _url; // launch address, with its ticket

        // Starts the binary with these arguments and logs in with the ticket of its first line
        void launch(std::vector<std::string> arguments)
        {
            arguments.push_back("--no-window");
            ASSERT_TRUE(this->_process.start(arguments)) << "cannot start " << XNOTE_E2E_BIN;

            const std::optional<std::string> line = this->_process.readLine(std::chrono::seconds(30));

            ASSERT_TRUE(line.has_value()) << "no launch address";
            this->_url = *line;
            ASSERT_EQ(this->_url.rfind("http://127.0.0.1:", 0), 0U) << this->_url;
            this->_port = static_cast<std::uint16_t>(std::stoul(this->_url.substr(17, this->_url.find('/', 17) - 17)));
        }

        httplib::Client client(void) const
        {
            httplib::Client http("127.0.0.1", this->_port);

            http.set_read_timeout(15);
            http.set_decompress(false); // the assets are sent gzip; this client has no zlib, the test reads the bytes
            return http;
        }

        httplib::Headers headers(void) const {return {{"Cookie", this->_cookie}, {"Origin", "http://127.0.0.1:" + std::to_string(this->_port)}};}

        void login(void)
        {
            httplib::Client http = this->client();
            const httplib::Result result = http.Get(this->_url.substr(this->_url.find("/?")));

            ASSERT_TRUE(result);
            ASSERT_EQ(result->status, 302);

            const std::string set = result->get_header_value("Set-Cookie");

            ASSERT_NE(set.find("xn_session="), std::string::npos);
            this->_cookie = set.substr(0, set.find(';'));
        }

        httplib::Result send(const std::string& method, const std::string& path, const std::string& body = "", const std::string& ifMatch = "")
        {
            httplib::Client http = this->client();
            httplib::Headers headers = this->headers();

            if (!ifMatch.empty()) headers.emplace("If-Match", ifMatch);
            if (method == "GET") return http.Get(path, headers);
            if (method == "POST") return http.Post(path, headers, body, "application/json");
            if (method == "PUT") return http.Put(path, headers, body, "application/json");
            return http.Delete(path, headers);
        }
};

} // namespace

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

TEST_F(E2eTest, WithoutBaseTheBinaryExitsWithAnError) {
    ASSERT_TRUE(this->_process.start({"--no-window"}));
    EXPECT_FALSE(this->_process.readLine(std::chrono::seconds(10)).has_value()); // no launch address: the process ended
    EXPECT_NE(this->_process.stop(), 0); // its status (the signal reaches a process that is already over: nothing happens)
}
