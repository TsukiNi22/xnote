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
##  @file Access.cpp

File Description:
##  Unit tests of the access rules: Host and Origin allowlists, single use ticket, session cookie
\**************************************************************/

#include "xnote/server/Access.hpp"
#include <gtest/gtest.h>
#include <optional>
#include <chrono>
#include <string>

/* ------------------------------- Access ------------------------------- */

TEST(Access, NothingIsAllowedBeforeBind) {
    xnote::server::Access access;

    EXPECT_FALSE(access.hostAllowed("127.0.0.1:8080"));
    EXPECT_FALSE(access.originAllowed("http://127.0.0.1:8080"));
}

TEST(Access, HostAllowlist) {
    xnote::server::Access access;

    access.bind(8080);
    EXPECT_TRUE(access.hostAllowed("127.0.0.1:8080"));
    EXPECT_TRUE(access.hostAllowed("localhost:8080"));
    EXPECT_TRUE(access.hostAllowed("LocalHost:8080"));
    EXPECT_FALSE(access.hostAllowed("127.0.0.1"));
    EXPECT_FALSE(access.hostAllowed("127.0.0.1:8081"));
    EXPECT_FALSE(access.hostAllowed("evil.example:8080"));
    EXPECT_FALSE(access.hostAllowed("localhost.evil.example:8080"));
    EXPECT_FALSE(access.hostAllowed("127.0.0.1:8080.evil.example"));
    EXPECT_FALSE(access.hostAllowed(""));
}

TEST(Access, OriginAllowlist) {
    xnote::server::Access access;

    access.bind(8080);
    EXPECT_TRUE(access.originAllowed("http://127.0.0.1:8080"));
    EXPECT_TRUE(access.originAllowed("http://localhost:8080"));
    EXPECT_FALSE(access.originAllowed("null"));
    EXPECT_FALSE(access.originAllowed("https://127.0.0.1:8080"));
    EXPECT_FALSE(access.originAllowed("http://127.0.0.1:9999"));
    EXPECT_FALSE(access.originAllowed("http://evil.example"));
    EXPECT_FALSE(access.originAllowed(""));
}

TEST(Access, RebindChangesThePort) {
    xnote::server::Access access;

    access.bind(1000);
    access.bind(2000);
    EXPECT_FALSE(access.hostAllowed("127.0.0.1:1000"));
    EXPECT_TRUE(access.hostAllowed("127.0.0.1:2000"));
}

TEST(Access, TicketIsRedeemedOnce) {
    xnote::server::Access access;
    const std::string ticket = access.issueTicket();
    const std::optional<std::string> session = access.redeem(ticket);

    EXPECT_EQ(ticket.size(), 64U); // 32 bytes in hex
    ASSERT_TRUE(session.has_value());
    EXPECT_EQ(session->size(), 64U);
    EXPECT_NE(*session, ticket);
    EXPECT_FALSE(access.redeem(ticket).has_value());
}

TEST(Access, TicketsAreRandom) {
    xnote::server::Access access;
    const std::string first = access.issueTicket();
    const std::string second = access.issueTicket();

    EXPECT_NE(first, second);
    EXPECT_FALSE(access.redeem(first).has_value()); // replaced by the second
}

TEST(Access, WrongTicketBurnsTheRightOne) {
    xnote::server::Access access;
    const std::string ticket = access.issueTicket();

    EXPECT_FALSE(access.redeem("wrong").has_value());
    EXPECT_FALSE(access.redeem(ticket).has_value()); // one try only: no guessing loop
}

TEST(Access, NoTicketIssued) {
    xnote::server::Access access;

    EXPECT_FALSE(access.redeem("").has_value());
    EXPECT_FALSE(access.redeem("anything").has_value());
}

TEST(Access, TicketExpires) {
    xnote::server::Access access(std::chrono::seconds(30));
    std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

    access.setClock([&now]() {return now;});

    const std::string ticket = access.issueTicket();

    now += std::chrono::seconds(31);
    EXPECT_FALSE(access.redeem(ticket).has_value());
}

TEST(Access, TicketValidUntilItsTtl) {
    xnote::server::Access access(std::chrono::seconds(30));
    std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

    access.setClock([&now]() {return now;});

    const std::string ticket = access.issueTicket();

    now += std::chrono::seconds(29);
    EXPECT_TRUE(access.redeem(ticket).has_value());
}

TEST(Access, SessionCookie) {
    xnote::server::Access access;
    const std::optional<std::string> session = access.redeem(access.issueTicket());

    ASSERT_TRUE(session.has_value());

    const std::string cookie = access.cookie(*session);

    EXPECT_NE(cookie.find("HttpOnly"), std::string::npos);
    EXPECT_NE(cookie.find("SameSite=Strict"), std::string::npos);
    EXPECT_NE(cookie.find("Path=/"), std::string::npos);
    EXPECT_TRUE(access.hasSession("xn_session=" + *session));
    EXPECT_TRUE(access.hasSession("other=1; xn_session=" + *session + "; more=2"));
    EXPECT_FALSE(access.hasSession("xn_session=" + std::string(64, '0')));
    EXPECT_FALSE(access.hasSession("xn_session="));
    EXPECT_FALSE(access.hasSession(""));
    EXPECT_FALSE(access.hasSession("other=" + *session));
}

TEST(Access, SeveralWindowsKeepTheirSession) {
    xnote::server::Access access;
    const std::string first = *access.redeem(access.issueTicket());
    const std::string second = *access.redeem(access.issueTicket());

    EXPECT_TRUE(access.hasSession("xn_session=" + first));
    EXPECT_TRUE(access.hasSession("xn_session=" + second));
}

TEST(Access, OldestSessionsAreDropped) {
    xnote::server::Access access;
    const std::string oldest = *access.redeem(access.issueTicket());
    std::string newest;

    for (int i = 0; i < 16; ++i)
        newest = *access.redeem(access.issueTicket());
    EXPECT_FALSE(access.hasSession("xn_session=" + oldest));
    EXPECT_TRUE(access.hasSession("xn_session=" + newest));
}

TEST(Access, ConstantTimeEquals) {
    EXPECT_TRUE(xnote::server::Access::equals("abc", "abc"));
    EXPECT_TRUE(xnote::server::Access::equals("", ""));
    EXPECT_FALSE(xnote::server::Access::equals("abc", "abd"));
    EXPECT_FALSE(xnote::server::Access::equals("abc", "abcd"));
    EXPECT_FALSE(xnote::server::Access::equals("abcd", "abc"));
    EXPECT_FALSE(xnote::server::Access::equals("", "a"));
}

TEST(Access, CookieValue) {
    EXPECT_EQ(xnote::server::Access::cookieValue("a=1; b=2", "b"), "2");
    EXPECT_EQ(xnote::server::Access::cookieValue("a=1;b=2", "b"), "2");
    EXPECT_EQ(xnote::server::Access::cookieValue("a=1; b=2", "a"), "1");
    EXPECT_EQ(xnote::server::Access::cookieValue("ab=1", "a"), "");
    EXPECT_EQ(xnote::server::Access::cookieValue("a=1", "c"), "");
    EXPECT_EQ(xnote::server::Access::cookieValue("", "a"), "");
    EXPECT_EQ(xnote::server::Access::cookieValue("a=", "a"), "");
}
