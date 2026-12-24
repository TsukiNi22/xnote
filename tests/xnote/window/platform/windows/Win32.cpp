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
##  @file Win32.cpp

File Description:
##  Unit tests of the Windows helpers: command line, origin rule, Edge lookup, console hook
\**************************************************************/

#include <windows.h> // before libutils (its _unused macro breaks winioctl.h)

#include <shellapi.h> // CommandLineToArgvW, needs windows.h first

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/window/Win32.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {
// What CreateProcessW gives the child: the line parsed back by the system
std::vector<std::wstring> parse_back(const std::vector<std::string>& argv)
{
    // CommandLineToArgvW treats the first word as the program name with its own (simpler) rules: give a plain one
    const std::wstring line = L"program.exe " + xnote::window::command_line(std::vector<std::string>(argv.begin(), argv.end()));
    int count = 0;
    LPWSTR* parts = CommandLineToArgvW(line.c_str(), &count);
    std::vector<std::wstring> result;

    for (int i = 1; i < count; i++)
        result.emplace_back(parts[i]);
    LocalFree(parts);
    return result;
}
}

TEST(Win32, QuoteLeavesPlainArgumentsAlone) {
    EXPECT_EQ(xnote::window::quote_argument("--app=http://127.0.0.1:8080/"), "--app=http://127.0.0.1:8080/");
    EXPECT_EQ(xnote::window::quote_argument("plain"), "plain");
}

TEST(Win32, QuoteWrapsWhatNeedsIt) {
    EXPECT_EQ(xnote::window::quote_argument(""), "\"\"");
    EXPECT_EQ(xnote::window::quote_argument("a b"), "\"a b\"");
    EXPECT_EQ(xnote::window::quote_argument("say \"hi\""), "\"say \\\"hi\\\"\"");
    EXPECT_EQ(xnote::window::quote_argument("C:\\Program Files\\"), "\"C:\\Program Files\\\\\"");
}

TEST(Win32, CommandLineRoundTripsThroughTheSystemParser) {
    const std::vector<std::string> argv = {"--user-data-dir=C:\\Temp\\xnote profile", "", "a\"b", "end\\", "two  spaces", "tab\there", "--window-size=1280,800", "caf\xC3\xA9"};
    const std::vector<std::wstring> parsed = parse_back(argv);

    ASSERT_EQ(parsed.size(), argv.size());
    for (std::size_t i = 0; i < argv.size(); i++)
        EXPECT_EQ(parsed[i], xnote::window::widen(argv[i])) << i; // xstyle: ignore LU-ARGS (the test reads the command line it builds)
}

TEST(Win32, ShellCharactersStayInsideOneArgument) {
    const std::vector<std::string> argv = {"--app=http://127.0.0.1/?a=1&b=2", "x & calc.exe", "| del *", "%PATH%"};
    const std::vector<std::wstring> parsed = parse_back(argv);

    ASSERT_EQ(parsed.size(), argv.size());
    for (std::size_t i = 0; i < argv.size(); i++)
        EXPECT_EQ(parsed[i], xnote::window::widen(argv[i])) << i;
}

TEST(Win32, WidenIsUtf8) {
    EXPECT_EQ(xnote::window::widen(""), L"");
    EXPECT_EQ(xnote::window::widen("abc"), L"abc");
    EXPECT_EQ(xnote::window::widen("caf\xC3\xA9"), L"caf\u00E9");
}

TEST(Win32, SameOriginAcceptsTheSameOnly) {
    EXPECT_TRUE(xnote::window::same_origin("http://127.0.0.1:8080/", "http://127.0.0.1:8080/api/x?a=1#top"));
    EXPECT_TRUE(xnote::window::same_origin("http://127.0.0.1:8080/?t=1", "http://127.0.0.1:8080"));
    EXPECT_TRUE(xnote::window::same_origin("http://LocalHost:80/", "http://localhost/"));
    EXPECT_TRUE(xnote::window::same_origin("https://notes.example/", "https://notes.example:443/a"));
    EXPECT_TRUE(xnote::window::same_origin("http://[::1]:9000/", "http://[::1]:9000/x"));
}

TEST(Win32, SameOriginRefusesTheOthers) {
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", "http://127.0.0.1:8081/"));
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", "https://127.0.0.1:8080/"));
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", "http://localhost:8080/"));
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", "http://127.0.0.1:8080.evil.example/"));
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", "http://127.0.0.1:8080@evil.example/"));
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", "http://user:pw@127.0.0.1:8080/"));
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", "file:///C:/Windows/win.ini"));
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", "javascript:alert(1)"));
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", "about:blank"));
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", "data:text/html,x"));
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", ""));
    EXPECT_FALSE(xnote::window::same_origin("", "http://127.0.0.1:8080/"));
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", "http://127.0.0.1:0/"));
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", "http://127.0.0.1:70000/"));
    EXPECT_FALSE(xnote::window::same_origin("http://127.0.0.1:8080/", "http://127.0.0.1:/"));
}

TEST(Win32, FirstExistingTakesTheFirstFile) {
    const std::filesystem::path root = std::filesystem::temp_directory_path() / "xnote-win32-first-existing";
    const std::filesystem::path first = root / "a.exe";
    const std::filesystem::path second = root / "b.exe";

    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "folder.exe");
    std::ofstream(second).put('x');
    EXPECT_EQ(xnote::window::first_existing({}), std::filesystem::path());
    EXPECT_EQ(xnote::window::first_existing({root / "missing.exe", root / "folder.exe"}), std::filesystem::path()); // a folder is not a program
    EXPECT_EQ(xnote::window::first_existing({root / "missing.exe", second, first}), second);
    std::ofstream(first).put('x');
    EXPECT_EQ(xnote::window::first_existing({first, second}), first);
    std::filesystem::remove_all(root);
}

TEST(Win32, EdgeCandidatesEndWithMsedge) {
    for (const std::filesystem::path& path: xnote::window::edge_candidates())
        if (!path.empty()) EXPECT_EQ(path.filename().wstring(), L"msedge.exe");
    EXPECT_EQ(xnote::window::edge_executable(), xnote::window::first_existing(xnote::window::edge_candidates()));
}

TEST(Win32, ExecutableFolderHoldsTheTestBinary) {
    const std::filesystem::path folder = xnote::window::executable_folder();

    EXPECT_FALSE(folder.empty());
    EXPECT_TRUE(std::filesystem::is_directory(folder));
}

TEST(Win32, ConsoleHookSetsAndRemoves) {
    EXPECT_TRUE(xnote::window::on_console_close([]() {}));
    EXPECT_TRUE(xnote::window::on_console_close([]() {})); // replaced
    EXPECT_TRUE(xnote::window::on_console_close({}));
    EXPECT_TRUE(xnote::window::on_console_close({})); // already removed
}
