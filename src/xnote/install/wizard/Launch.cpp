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
##  @file Launch.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#ifdef _WIN32
    #include <windows.h> // before libutils (its _unused macro breaks winioctl.h)
#else
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <spawn.h>
    #include <fcntl.h>
    #include <thread>
    extern char** environ;
#endif
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Wizard.hpp"
#include <system_error>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;
using utils::exception::ErrorException;
using utils::exception::ExternalCode;

/* ------------------------------- launch ------------------------------- */

void xnote::install::Wizard::launch(const xnote::install::WizardResult& result)
{
    std::error_code error;

    if (result.launch.empty() || !fs::is_regular_file(result.launch, error)) throw ErrorException(ExternalCode::InstallLaunchRefused);
    #ifdef _WIN32
        std::wstring line = L"\"" + result.launch.wstring() + L"\"";
        std::wstring folder = result.launch.parent_path().wstring();
        STARTUPINFOW startup = {};
        PROCESS_INFORMATION info = {};

        startup.cb = sizeof(startup);
        // its own process group, outside the Job object of this process (which kills its children with it)
        BOOL made = CreateProcessW(result.launch.c_str(), line.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP | CREATE_BREAKAWAY_FROM_JOB, nullptr, folder.c_str(), &startup, &info);

        if (!made) made = CreateProcessW(result.launch.c_str(), line.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP, nullptr, folder.c_str(), &startup, &info);
        if (!made) throw ErrorException(ExternalCode::InstallLaunchRefused);
        CloseHandle(info.hThread);
        CloseHandle(info.hProcess);
    #else
        posix_spawn_file_actions_t actions;
        posix_spawnattr_t attributes;
        const std::string path = result.launch.string();
        const std::string folder = result.launch.parent_path().string();
        char* const argv[] = {const_cast<char*>(path.c_str()), nullptr};
        pid_t pid = 0;

        if (posix_spawn_file_actions_init(&actions) != 0) throw ErrorException(ExternalCode::InstallLaunchRefused);
        if (posix_spawnattr_init(&attributes) != 0) {
            posix_spawn_file_actions_destroy(&actions);
            throw ErrorException(ExternalCode::InstallLaunchRefused);
        }
        posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
        posix_spawn_file_actions_addopen(&actions, 1, "/dev/null", O_WRONLY, 0);
        posix_spawn_file_actions_addopen(&actions, 2, "/dev/null", O_WRONLY, 0);
        posix_spawn_file_actions_addchdir_np(&actions, folder.c_str());
        posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSID); // its own session: no parent-death signal, no signal of our group
        const int rc = posix_spawn(&pid, path.c_str(), &actions, &attributes, argv, environ);

        posix_spawn_file_actions_destroy(&actions);
        posix_spawnattr_destroy(&attributes);
        if (rc != 0) throw ErrorException(ExternalCode::InstallLaunchRefused);
        std::thread([pid]() { // reaped when it ends: no zombie
            int status = 0;

            (void)::waitpid(pid, &status, 0);
        }).detach();
    #endif
}
