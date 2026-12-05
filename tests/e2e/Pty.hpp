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
##  @file Pty.hpp

File Description:
##  The xnote binary started on a pseudo terminal by the end to end tests: what it draws, the keys sent to it
\**************************************************************/

#ifndef PTY_H
    #define PTY_H

    #include <string_view>     // std::string_view
    #include <sys/wait.h>      // waitpid
    #include <unistd.h>        // read, write, close
    #include <signal.h>        // kill
    #include <poll.h>          // poll
    #include <vector>          // std::vector
    #include <chrono>          // std::chrono
    #include <thread>          // std::this_thread
    #include <string>          // std::string
    #include <pty.h>           // forkpty

namespace tests::e2e { // namespace start

// The child is the binary under test with a terminal of 100x30: it is signalled by its own pid only
class PtyProcess {
    private:
        pid_t _pid = -1;
        int _master = -1;
        std::string _screen; // everything the child wrote, escape sequences included

    public:
        // Reads for at most `timeout` until `text` is in what the child wrote (true), or the child ended / the time ran out
        bool waitFor(const std::string& text, const std::chrono::seconds timeout)
        {
            const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + timeout;

            while (this->_screen.find(text) == std::string::npos) {
                const std::chrono::milliseconds left = std::chrono::duration_cast<std::chrono::milliseconds>(end - std::chrono::steady_clock::now());
                struct pollfd wait = {this->_master, POLLIN, 0};
                char chunk[4096];

                if (left.count() <= 0 || ::poll(&wait, 1, static_cast<int>(left.count())) <= 0) return false;

                const ssize_t got = ::read(this->_master, chunk, sizeof(chunk));

                if (got <= 0) return false; // the child ended
                this->_screen.append(chunk, static_cast<std::size_t>(got));
            }
            return true;
        }

        void send(const std::string_view keys) const {(void)!::write(this->_master, keys.data(), keys.size());};
        const std::string& screen(void) const        {return this->_screen;};

        // True when the child ended by itself within the limit; its exit status goes to `status`
        bool waitEnd(const std::chrono::seconds timeout, int& status)
        {
            const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + timeout;
            int raw = 0;

            while (this->_pid > 0 && std::chrono::steady_clock::now() < end) {
                char chunk[4096];
                struct pollfd wait = {this->_master, POLLIN, 0};

                if (::poll(&wait, 1, 20) > 0) (void)!::read(this->_master, chunk, sizeof(chunk)); // the child never blocks on a full terminal
                if (::waitpid(this->_pid, &raw, WNOHANG) == this->_pid) {
                    this->_pid = -1;
                    status = WIFEXITED(raw) ? WEXITSTATUS(raw) : -1;
                    return true;
                }
            }
            return false;
        }

        int stop(void)
        {
            int status = -1;

            if (this->_pid <= 0) return -1;
            (void)::kill(this->_pid, SIGTERM);
            if (!this->waitEnd(std::chrono::seconds(10), status)) {
                (void)::kill(this->_pid, SIGKILL);
                (void)::waitpid(this->_pid, &status, 0);
                this->_pid = -1;
                return -1;
            }
            return status;
        }

        bool start(const std::string& binary, const std::vector<std::string>& arguments)
        {
            struct winsize size = {};

            size.ws_col = 100;
            size.ws_row = 30;
            this->_pid = ::forkpty(&this->_master, nullptr, nullptr, &size);
            if (this->_pid < 0) return false;
            if (this->_pid == 0) { // the child: exec at once (no allocation that a thread of the test could hold)
                std::vector<char*> argv;
                std::string name = binary;
                std::vector<std::string> words = arguments;

                argv.push_back(name.data());
                for (std::string& word: words) argv.push_back(word.data());
                argv.push_back(nullptr);
                (void)::execv(binary.c_str(), argv.data());
                ::_exit(127);
            }
            return true;
        }

        PtyProcess() = default;
        PtyProcess(const PtyProcess& other) = delete;
        PtyProcess& operator=(const PtyProcess& other) = delete;

        ~PtyProcess()
        {
            (void)this->stop();
            if (this->_master >= 0) (void)::close(this->_master);
        }
};

} // namespace end

#endif /* PTY_H */
