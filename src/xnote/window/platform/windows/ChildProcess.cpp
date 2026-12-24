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
##  Child process tied to the core: CreateProcessW inside a Job object that kills it when the core ends (Windows)
\**************************************************************/

#include <windows.h> // before libutils (its _unused macro breaks winioctl.h)

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/ChildProcess.hpp"
#include "xnote/window/Win32.hpp"
#include <string>
#include <vector>

void xnote::window::ChildProcess::start(const std::vector<std::string>& argv)
{
    if (argv.empty() || argv.front().empty()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowSpawnFailed, "no program to start");
    if (this->_handle != nullptr) this->terminate();

    // The Job comes first: the child is put in it before its first instruction, so it can never escape
    HANDLE job = CreateJobObjectW(nullptr, nullptr);

    if (job == nullptr) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowSpawnFailed, "CreateJobObjectW error " + std::to_string(GetLastError()));

    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {};

    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; // the core ends (any way): the system closes the handle and kills the child
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) _unlikely {
        const DWORD error = GetLastError();

        CloseHandle(job);
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowSpawnFailed, "SetInformationJobObject error " + std::to_string(error));
    }

    std::wstring line = xnote::window::command_line(argv); // CreateProcessW may write in it
    const std::wstring program = xnote::window::widen(argv.front());
    STARTUPINFOW startup = {};
    PROCESS_INFORMATION info = {};

    startup.cb = sizeof(startup);
    if (!CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT, nullptr, nullptr, &startup, &info)) _unlikely {
        const DWORD error = GetLastError();

        CloseHandle(job);
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowSpawnFailed, "CreateProcessW error " + std::to_string(error));
    }
    if (!AssignProcessToJobObject(job, info.hProcess)) _unlikely {
        const DWORD error = GetLastError();

        TerminateProcess(info.hProcess, 1);
        CloseHandle(info.hThread);
        CloseHandle(info.hProcess);
        CloseHandle(job);
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowSpawnFailed, "AssignProcessToJobObject error " + std::to_string(error));
    }
    ResumeThread(info.hThread);
    CloseHandle(info.hThread);
    this->_handle = info.hProcess;
    this->_job = job;
    this->_pid = static_cast<long>(info.dwProcessId);
}

void xnote::window::ChildProcess::wait(void) noexcept
{
    HANDLE own = nullptr;

    if (this->_handle == nullptr) return;
    // A copy of the handle: terminate() may close the original while this thread waits
    if (!DuplicateHandle(GetCurrentProcess(), static_cast<HANDLE>(this->_handle), GetCurrentProcess(), &own, SYNCHRONIZE, FALSE, 0)) return;
    WaitForSingleObject(own, INFINITE);
    CloseHandle(own);
}

void xnote::window::ChildProcess::terminate(void) noexcept
{
    HANDLE process = static_cast<HANDLE>(this->_handle);
    HANDLE job = static_cast<HANDLE>(this->_job);

    if (process == nullptr) return;
    this->_handle = nullptr;
    this->_job = nullptr;
    this->_pid = -1;
    if (job != nullptr) {
        TerminateJobObject(job, 1); // the child and everything it started (the browser has several processes)
        CloseHandle(job);
    }
    TerminateProcess(process, 1);
    WaitForSingleObject(process, 2000);
    CloseHandle(process);
}

bool xnote::window::ChildProcess::running(void) const noexcept
{
    DWORD code = 0;

    if (this->_handle == nullptr) return false;
    return GetExitCodeProcess(static_cast<HANDLE>(this->_handle), &code) && code == STILL_ACTIVE;
}
