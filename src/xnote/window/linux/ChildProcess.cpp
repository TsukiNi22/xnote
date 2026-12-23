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
##  @file ChildProcess.cpp

File Description:
##  Child process tied to the core (Linux): PR_SET_PDEATHSIG, no shell
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/ChildProcess.hpp"
#include <sys/prctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <cstring>
#include <cerrno>
#include <chrono>
#include <thread>
#include <string>
#include <vector>

void xnote::window::ChildProcess::start(const std::vector<std::string>& argv)
{
    if (argv.empty() || this->_pid.load() > 0) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowSpawnFailed, "no program to start, or one is already running");

    // Everything the child needs is built before the fork: only async-signal-safe calls run in it
    std::vector<std::string> copy = argv;
    std::vector<char*> pointers;
    int report[2];

    for (std::string& argument: copy) pointers.push_back(argument.data());
    pointers.push_back(nullptr);
    if (pipe2(report, O_CLOEXEC) != 0) _unlikely // xstyle: ignore LU-SYSCALL
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowSpawnFailed, "pipe failed");

    const pid_t parent = getpid();
    const pid_t pid = fork(); // xstyle: ignore LU-SYSCALL

    if (pid < 0) {
        close(report[0]);
        close(report[1]);
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowSpawnFailed, "fork failed");
    }
    if (pid == 0) {
        // The child: dies with the core, own process group (a Ctrl+C on the terminal reaches the core only), no standard streams
        const int null = open("/dev/null", O_RDWR);
        int error = 0;

        prctl(PR_SET_PDEATHSIG, SIGKILL);
        if (getppid() != parent) _exit(127); // the core is already gone
        setpgid(0, 0);
        if (null >= 0) {
            (void)dup2(null, 0); // xstyle: ignore LU-SYSCALL
            (void)dup2(null, 1); // xstyle: ignore LU-SYSCALL
            (void)dup2(null, 2); // xstyle: ignore LU-SYSCALL
            if (null > 2) close(null);
        }
        (void)execv(pointers[0], pointers.data());
        error = errno;
        (void)!write(report[1], &error, sizeof(error)); // the exec failed: the parent reads why
        _exit(127);
    }
    close(report[1]);

    int error = 0;
    ssize_t count;

    do count = read(report[0], &error, sizeof(error)); while (count < 0 && errno == EINTR); // closed by the exec: 0 bytes
    close(report[0]);
    if (count == static_cast<ssize_t>(sizeof(error))) {
        (void)waitpid(pid, nullptr, 0);
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowSpawnFailed, "the program could not be executed: " + std::string(std::strerror(error)));
    }
    this->_pid.store(pid);
}

void xnote::window::ChildProcess::wait(void) noexcept
{
    long pid = this->_pid.load();
    int status = 0;

    if (pid <= 0) return;
    while (waitpid(static_cast<pid_t>(pid), &status, 0) < 0 && errno == EINTR) {}
    this->_pid.compare_exchange_strong(pid, -1); // reaped here, or by terminate(): ECHILD ends the loop as well
}

void xnote::window::ChildProcess::terminate(void) noexcept
{
    long pid = this->_pid.load();

    if (pid <= 0) return;
    (void)kill(static_cast<pid_t>(pid), SIGTERM);
    // A short grace, then SIGKILL; wait() on another thread may reap it first
    for (int step = 0; step < 40; step++) {
        if (waitpid(static_cast<pid_t>(pid), nullptr, WNOHANG) != 0) { // reaped, or already reaped elsewhere (-1)
            this->_pid.compare_exchange_strong(pid, -1);
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if (this->_pid.load() != pid) return;
    }
    (void)kill(static_cast<pid_t>(pid), SIGKILL);
    (void)waitpid(static_cast<pid_t>(pid), nullptr, 0);
    this->_pid.compare_exchange_strong(pid, -1);
}

bool xnote::window::ChildProcess::running(void) const noexcept // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return this->_pid.load() > 0;
}
