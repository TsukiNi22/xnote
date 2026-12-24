/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Tools.cpp

File Description:
##  Tools
\**************************************************************/

#include "xnote/osint/Tools.hpp"
#include "xnote/api/Support.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <cstdlib>
#include <fstream>
#include <chrono>
#include <string>
#include <vector>
#if !defined(_WIN32)
    #include <unistd.h>
#endif

using utils::exception::ExternalCode;
using tests::api::expectCode;
namespace osint = xnote::osint;
using Args = std::vector<std::string>;

/* ------------------------------- Arguments ------------------------------- */

TEST(OsintTools, ProxyOfTheRoute) {
    const Args sherlock = osint::toolArguments({"sherlock", "username", "ines", "socks5h://127.0.0.1:9050", ""});
    const Args maigret = osint::toolArguments({"maigret", "username", "ines", "socks5h://127.0.0.1:9050", ""});

    ASSERT_GE(sherlock.size(), 3U);
    EXPECT_EQ(sherlock[0], "--proxy");
    EXPECT_EQ(sherlock[1], "socks5h://127.0.0.1:9050");
    EXPECT_EQ(sherlock.back(), "ines");
    EXPECT_EQ(maigret[1], "socks5://127.0.0.1:9050");
}

TEST(OsintTools, NoProxyOptionMeansDirectOnly) {
    expectCode([] {(void)osint::toolArguments({"whois", "domain", "example.org", "socks5h://127.0.0.1:9050", ""});}, ExternalCode::OsintToolMissing);
    EXPECT_EQ(osint::toolArguments({"whois", "domain", "example.org", "", ""}), Args{"example.org"});
    EXPECT_EQ(osint::toolArguments({"dig", "ip", "192.0.2.1", "", ""}), (Args{"+noall", "+answer", "-x", "192.0.2.1"}));
}

TEST(OsintTools, RefusedRequests) {
    expectCode([] {(void)osint::toolArguments({"rm", "name", "x", "", ""});}, ExternalCode::OsintToolMissing);
    expectCode([] {(void)osint::toolArguments({"sherlock", "username", "--output=x", "", ""});}, ExternalCode::OsintInvalidSeed);
    expectCode([] {(void)osint::toolArguments({"sherlock", "domain", "example.org", "", ""});}, ExternalCode::OsintInvalidSeed);
}

/* ------------------------------- Output ------------------------------- */

TEST(OsintTools, RowsOfTheOutput) {
    const std::vector<osint::Row> accounts = osint::toolRows("sherlock", "[*] start\n[+] Site: https://site.example/ines\n", "ines");
    const std::vector<osint::Row> domains = osint::toolRows("subfinder", "a.example.org\nexample.org\nnoise line\nb.other.example\n", "example.org");
    const std::vector<osint::Row> fields = osint::toolRows("whois", "Registrar: Fake Registrar\n   Name Server: ns.example.org\nRegistrant: x\n", "example.org");
    const std::vector<osint::Row> records = osint::toolRows("dig", "example.org.\t60\tIN\tA\t192.0.2.1\n", "example.org");

    ASSERT_EQ(accounts.size(), 1U);
    EXPECT_EQ(accounts[0].url, "https://site.example/ines");
    ASSERT_EQ(domains.size(), 1U);
    EXPECT_EQ(domains[0].value, "a.example.org");
    ASSERT_EQ(fields.size(), 2U);
    EXPECT_EQ(fields[0].kind, "registrar");
    ASSERT_EQ(records.size(), 1U);
    EXPECT_EQ(records[0].value, "A 192.0.2.1");
}

/* ------------------------------- Running -------------------------------- */

#if !defined(_WIN32)
    TEST(OsintTools, ARunningToolStopsWhenTold) {
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("xnote-test-tool-" + std::to_string(::getpid()));
        const std::string before = std::getenv("PATH") == nullptr ? "" : std::getenv("PATH");

        std::filesystem::create_directories(folder);
        std::ofstream(folder / "whois") << "#!/bin/sh\nexec sleep 30\n";
        std::filesystem::permissions(folder / "whois", std::filesystem::perms::owner_all);
        (void)::setenv("PATH", (folder.string() + ":" + before).c_str(), 1);

        const osint::ToolRunner runner(folder);
        osint::LookupRequest request{"whois", "domain", "example.org", "", ""};
        int asked = 0;

        request.stopped = [&asked]() {return ++asked > 2;}; // the right goes while it runs

        const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

        expectCode([&]() { (void)runner.run(request); }, ExternalCode::NetRequestFailed);
        EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));
        (void)::setenv("PATH", before.c_str(), 1);
        std::filesystem::remove_all(folder);
    }
#endif
