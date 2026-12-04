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
##  @file OpenUrl.cpp

File Description:
##  Open an address with xdg-open (Linux)
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/OpenUrl.hpp"
#include <sys/types.h>
#include <sys/wait.h>
#include <spawn.h>
#include <fcntl.h>
#include <cstring>
#include <thread>
#include <string>

extern char** environ;

void xnote::window::open_url(const std::string& url)
{
    if (!xnote::window::valid_url(url)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowInvalidUrl, "the address is not an http(s) one");

    // The argument array: no shell, the address is one argument
    char program[] = "xdg-open";
    std::string address = url;
    char* argv[] = {program, address.data(), nullptr};

    // No terminal for the child (xdg-open prints its errors), its own session: a Ctrl+C on xnote does not reach the browser
    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attributes;
    posix_spawn_file_actions_init(&actions);
    posix_spawnattr_init(&attributes);
    posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&actions, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&actions, 2, "/dev/null", O_WRONLY, 0);
    posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSID);

    pid_t pid = -1;
    const int status = posix_spawnp(&pid, program, &actions, &attributes, argv, environ);
    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attributes);
    if (status != 0) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowOpenFailed, std::string("xdg-open: ") + std::strerror(status));

    // Reaped once it ends (it can be the browser itself, never killed by xnote)
    std::thread([pid]() {int wstatus = 0; (void)waitpid(pid, &wstatus, 0);}).detach();
}
