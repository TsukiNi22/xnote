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
##  @file E2e.hpp

File Description:
##  What the end to end tests share: the xnote binary started by the test, its event stream, a logged-in client
\**************************************************************/

#ifndef E2E_H
    #define E2E_H

    #include <gtest/gtest.h>  // TEST_F, EXPECT_*

    #ifndef XNOTE_E2E_BIN
        #error "XNOTE_E2E_BIN is defined by tests/CMakeLists.txt (path of the xnote binary)"
    #endif

    #include "tools/TempDir.hpp"   // tests::tools::TempDir
    #include <condition_variable>  // std::condition_variable
    #include <system_error>        // std::error_code
    #include <string_view>         // std::string_view
    #include <filesystem>          // std::filesystem::path
    #include <sys/wait.h>          // waitpid
    #include <httplib.h>           // httplib::Client
    #include <optional>            // std::optional
    #include <signal.h>            // kill, SIGTERM
    #include <unistd.h>            // pipe, read, close
    #include <spawn.h>             // posix_spawn
    #include <fcntl.h>             // fcntl
    #include <cstdlib>             // environ users
    #include <cstddef>             // std::size_t
    #include <poll.h>              // poll
    #include <chrono>              // std::chrono
    #include <thread>              // std::thread
    #include <memory>              // std::unique_ptr
    #include <string>              // std::string
    #include <vector>              // std::vector
    #include <mutex>               // std::mutex

    extern char** environ;

extern char** environ;

namespace tests::e2e { // namespace start

/* ------------------------------- process ------------------------------- */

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

        // True when the process ended by itself within the limit (a wipe closes the app); its exit status goes to `status`
        bool waitEnd(const std::chrono::seconds timeout, int& status)
        {
            const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + timeout;
            int raw = 0;

            while (this->_pid > 0 && std::chrono::steady_clock::now() < end) {
                if (::waitpid(this->_pid, &raw, WNOHANG) == this->_pid) {
                    this->_pid = -1;
                    status = WIFEXITED(raw) ? WEXITSTATUS(raw) : -1;
                    return true;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            return false;
        }

        bool start(const std::vector<std::string>& arguments, const std::string& binary = XNOTE_E2E_BIN)
        {
            std::vector<std::string> words = {binary};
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
            const int error = posix_spawn(&this->_pid, binary.c_str(), &actions, nullptr, argv.data(), environ);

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
inline std::uint64_t revOf(const std::string& body)
{
    const std::size_t at = body.find("\"rev\":");

    return at == std::string::npos ? 0 : std::stoull(body.substr(at + 6));
}

inline bool has(const httplib::Result& result, const std::string& text)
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
        void launch(std::vector<std::string> arguments, const std::string& binary = XNOTE_E2E_BIN)
        {
            arguments.push_back("--no-window");
            ASSERT_TRUE(this->_process.start(arguments, binary)) << "cannot start " << binary;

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

} // namespace end

#endif /* E2E_H */
