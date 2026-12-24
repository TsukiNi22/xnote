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
##  @file Lookups.cpp

File Description:
##  Lookups
\**************************************************************/

#include "xnote/net/FakeClient.hpp"
#include "xnote/osint/Lookups.hpp"
#include "xnote/api/Support.hpp"
#include <gtest/gtest.h>
#include <string>
#include <vector>

using utils::exception::ExternalCode;
using tests::api::expectCode;
namespace osint = xnote::osint;

/* ------------------------------- Seeds ------------------------------- */

TEST(OsintSeed, ValidValues) {
    EXPECT_TRUE(osint::isValidSeed(osint::Seed::Username, "ines.martin"));
    EXPECT_TRUE(osint::isValidSeed(osint::Seed::Email, "ines@example.org"));
    EXPECT_TRUE(osint::isValidSeed(osint::Seed::Phone, "+1 (202) 555-0100"));
    EXPECT_TRUE(osint::isValidSeed(osint::Seed::Domain, "www.example.org"));
    EXPECT_TRUE(osint::isValidSeed(osint::Seed::Ip, "192.0.2.1"));
    EXPECT_EQ(osint::seedOf("place"), osint::Seed::Place);
    EXPECT_EQ(osint::seedOf("car"), std::nullopt);
}

TEST(OsintSeed, NothingReadAsAnOptionOrALocalTarget) {
    EXPECT_FALSE(osint::isValidSeed(osint::Seed::Username, "-rf"));
    EXPECT_FALSE(osint::isValidSeed(osint::Seed::Username, "a;b"));
    EXPECT_FALSE(osint::isValidSeed(osint::Seed::Name, "--help"));
    EXPECT_FALSE(osint::isValidSeed(osint::Seed::Name, "a\nb"));
    EXPECT_FALSE(osint::isValidSeed(osint::Seed::Email, "ines@localhost"));
    EXPECT_FALSE(osint::isValidSeed(osint::Seed::Domain, "printer.local"));
    EXPECT_FALSE(osint::isValidSeed(osint::Seed::Ip, "127.0.0.1"));
    EXPECT_FALSE(osint::isValidSeed(osint::Seed::Ip, "192.168.1.1"));
}

/* ------------------------------- Parsers ------------------------------- */

TEST(OsintLookups, DnsAndCertificates) {
    const std::vector<osint::Row> dns = osint::rowsOf("dns", R"({"Answer":[{"type":1,"data":"192.0.2.1"},{"type":15,"data":"10 mail.example.org."}]})");
    const std::vector<osint::Row> certificates = osint::rowsOf("crtsh", R"([{"name_value":"*.a.example.org\na.example.org","not_before":"2026-01-02T00:00:00"}])");

    ASSERT_EQ(dns.size(), 2U);
    EXPECT_EQ(dns[0].value, "A 192.0.2.1");
    EXPECT_EQ(dns[1].name, "mail.example.org");
    ASSERT_EQ(certificates.size(), 1U);
    EXPECT_EQ(certificates[0].note, "2026-01-02");
}

TEST(OsintLookups, PhoneCountryOffline) {
    const std::vector<osint::Row> rows = osint::phoneRows("00 33 1 99 00 00 00");

    ASSERT_EQ(rows.size(), 2U);
    EXPECT_EQ(rows[0].value, "France");
    EXPECT_TRUE(osint::phoneRows("01 99 00 00 00").empty());
}

/* ------------------------------- Requests ------------------------------- */

TEST(OsintLookups, KeyInAHeaderOnly) {
    tests::net::FakeClient client;

    client.answer(R"([{"Name":"Fake","BreachDate":"2026-01-01"}])");
    const osint::Answer answer = osint::lookup(client, {"hibp", "email", "ines@example.org", "socks5h://127.0.0.1:9050", "fake-key"});

    ASSERT_EQ(client.calls.size(), 1U);
    EXPECT_EQ(client.calls[0].url.find("fake-key"), std::string::npos);
    EXPECT_EQ(client.calls[0].headers, std::vector<std::string>{"hibp-api-key: fake-key"});
    ASSERT_EQ(answer.rows.size(), 1U);
    EXPECT_EQ(answer.fingerprint.size(), 64U);
}

TEST(OsintLookups, ReverseNameOfAnAddress) {
    tests::net::FakeClient client;

    client.answer("{}");
    (void)osint::lookup(client, {"dns", "ip", "192.0.2.1", "", ""});
    ASSERT_EQ(client.calls.size(), 1U);
    EXPECT_NE(client.calls[0].url.find("name=1.2.0.192.in-addr.arpa&type=PTR"), std::string::npos);
}

TEST(OsintLookups, RefusedRequests) {
    tests::net::FakeClient client;

    expectCode([&] {(void)osint::lookup(client, {"other", "email", "ines@example.org", "", ""});}, ExternalCode::OsintToolMissing);
    expectCode([&] {(void)osint::lookup(client, {"crtsh", "email", "ines@example.org", "", ""});}, ExternalCode::OsintInvalidSeed);
    expectCode([&] {(void)osint::lookup(client, {"hibp", "email", "ines@example.org", "", ""});}, ExternalCode::OsintToolMissing);
    EXPECT_TRUE(client.calls.empty());
    client.answer("", 429);
    expectCode([&] {(void)osint::lookup(client, {"crtsh", "domain", "example.org", "", ""});}, ExternalCode::NetRequestFailed);
}
