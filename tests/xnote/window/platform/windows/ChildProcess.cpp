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
##  Unit tests of the child process in a Job object (Windows)
\**************************************************************/

#include <windows.h> // before libutils (its _unused macro breaks winioctl.h)

#include <tlhelp32.h> // process snapshot, needs windows.h first

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/window/ChildProcess.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <cstdlib>
#include <cctype>
#include <string>
#include <vector>
#include <set>

namespace {
std::string system_file(const char* name)
{
    char buffer[MAX_PATH] = {};

    GetSystemDirectoryA(buffer, MAX_PATH);
    return std::string(buffer) + "\\" + name;
}

// The pids of the processes with this image name now
std::set<DWORD> pids_of(const std::string& image)
{
    std::set<DWORD> result;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 entry = {};

    entry.dwSize = sizeof(entry);
    if (snapshot == INVALID_HANDLE_VALUE) return result;
    for (BOOL more = Process32First(snapshot, &entry); more; more = Process32Next(snapshot, &entry)) {
        std::string name = entry.szExeFile;

        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) {return static_cast<char>(std::tolower(c));});
        if (name == image) result.insert(entry.th32ProcessID);
    }
    CloseHandle(snapshot);
    return result;
}

// The pids that appeared since the baseline (the child just started), waiting a little for the system to show them
std::set<DWORD> appeared(const std::string& image, const std::set<DWORD>& baseline)
{
    std::set<DWORD> result;

    for (int attempt = 0; attempt < 50 && result.empty(); attempt++) {
        for (const DWORD pid: pids_of(image))
            if (baseline.count(pid) == 0) result.insert(pid);
        if (result.empty()) Sleep(100);
    }
    return result;
}

// True when none of these pids runs any more (they get 5 s)
bool all_gone(const std::string& image, const std::set<DWORD>& pids)
{
    for (int attempt = 0; attempt < 50; attempt++) {
        bool alive = false;

        for (const DWORD pid: pids_of(image))
            if (pids.count(pid) != 0) alive = true;
        if (!alive) return true;
        Sleep(100);
    }
    return false;
}

// cmd.exe: ends at once with a given code
std::vector<std::string> quick(const int code)
{
    return {system_file("cmd.exe"), "/c", "exit " + std::to_string(code)};
}

// A command that stays alive for a minute (the tests end it)
std::vector<std::string> slow(void)
{
    return {system_file("cmd.exe"), "/c", "ping -n 60 127.0.0.1 >nul"};
}
}

TEST(ChildProcess, DefaultIsNotRunning) {
    xnote::window::ChildProcess child;

    EXPECT_FALSE(child.running());
    child.wait(); // returns at once
    child.terminate(); // no effect
}

TEST(ChildProcess, StartWaitEnds) {
    xnote::window::ChildProcess child;

    child.start(quick(0));
    child.wait();
    EXPECT_FALSE(child.running());
}

TEST(ChildProcess, EmptyArgumentsThrow) {
    xnote::window::ChildProcess child;

    EXPECT_THROW(child.start({}), utils::exception::ErrorException);
    EXPECT_THROW(child.start({""}), utils::exception::ErrorException);
}

TEST(ChildProcess, MissingProgramThrowsAndLeavesNothing) {
    xnote::window::ChildProcess child;

    EXPECT_THROW(child.start({"C:\\xnote-does-not-exist\\nothing.exe"}), utils::exception::ErrorException);
    EXPECT_FALSE(child.running());
}

TEST(ChildProcess, RunsInAJobThatKillsOnClose) {
    const std::set<DWORD> before = pids_of("cmd.exe");
    xnote::window::ChildProcess child;

    child.start(slow());
    ASSERT_TRUE(child.running());

    const std::set<DWORD> started = appeared("cmd.exe", before);

    ASSERT_FALSE(started.empty());

    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, *started.begin());
    BOOL in_job = FALSE;

    ASSERT_NE(process, nullptr);
    // Wine may not implement IsProcessInJob: the membership is checked only where the call works (real Windows)
    const BOOL answered = IsProcessInJob(process, nullptr, &in_job);

    CloseHandle(process);
    if (answered) EXPECT_TRUE(in_job);
    else GTEST_LOG_(WARNING) << "IsProcessInJob is not available here: Job membership not checked";
    child.terminate();
    EXPECT_FALSE(child.running());
    EXPECT_TRUE(all_gone("cmd.exe", started));
}

TEST(ChildProcess, TerminateEndsTheChildAndTheNextStartWorks) {
    xnote::window::ChildProcess child;

    child.start(slow());
    EXPECT_TRUE(child.running());
    child.terminate();
    EXPECT_FALSE(child.running());
    child.start(quick(0));
    child.wait();
    EXPECT_FALSE(child.running());
}

TEST(ChildProcess, DestructorKillsTheChild) {
    const std::set<DWORD> before = pids_of("cmd.exe");
    std::set<DWORD> started;

    {
        xnote::window::ChildProcess child;

        child.start(slow());
        ASSERT_TRUE(child.running());
        started = appeared("cmd.exe", before);
        ASSERT_FALSE(started.empty());
    }
    EXPECT_TRUE(all_gone("cmd.exe", started));
}

TEST(ChildProcess, WaitReturnsWhenAnotherThreadTerminates) {
    xnote::window::ChildProcess child;

    child.start(slow());
    ASSERT_TRUE(child.running());

    HANDLE killer = CreateThread(nullptr, 0, [](LPVOID parameter) -> DWORD {
        Sleep(300);
        static_cast<xnote::window::ChildProcess*>(parameter)->terminate();
        return 0;
    }, &child, 0, nullptr);

    ASSERT_NE(killer, nullptr);
    child.wait();
    WaitForSingleObject(killer, 5000);
    CloseHandle(killer);
    EXPECT_FALSE(child.running());
}
