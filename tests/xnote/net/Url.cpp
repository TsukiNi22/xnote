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
##  @file Url.cpp

File Description:
##  Url
\**************************************************************/

#include "xnote/net/Url.hpp"
#include <gtest/gtest.h>
#include <optional>

/* ------------------------------- Parse ------------------------------- */

TEST(NetUrl, PartsOfAnAddress) {
    const std::optional<xnote::net::Url> url = xnote::net::parseUrl("HTTPS://Example.ORG:8443/a/b?x=1#frag");

    ASSERT_TRUE(url.has_value());
    EXPECT_EQ(url->scheme, "https");
    EXPECT_EQ(url->host, "example.org");
    EXPECT_EQ(url->port, 8443);
    EXPECT_EQ(url->path, "/a/b");
    EXPECT_EQ(url->query, "x=1");
    EXPECT_EQ(xnote::net::textOf(*url), "https://example.org:8443/a/b?x=1");
}

TEST(NetUrl, Ipv6KeepsItsBrackets) {
    const std::optional<xnote::net::Url> url = xnote::net::parseUrl("http://[2001:db8::1]:80/");

    ASSERT_TRUE(url.has_value());
    EXPECT_EQ(url->host, "2001:db8::1");
    EXPECT_EQ(xnote::net::textOf(*url), "http://[2001:db8::1]:80/");
}

TEST(NetUrl, RefusedAddresses) {
    for (const char* text: {"", "example.org", "ftp://example.org", "file:///etc/hosts", "http://user@example.org/", "http://", "http://example.org:x/", "http://exa mple.org/", "http://example.org\\@other.example/", "http://%6cocalhost/"})
        EXPECT_FALSE(xnote::net::parseUrl(text).has_value()) << text;
}

/* ------------------------------- Hosts ------------------------------- */

TEST(NetUrl, LocalHosts) {
    for (const char* host: {"localhost", "printer.local", "127.0.0.1", "10.0.0.1", "192.168.1.1", "169.254.0.1", "::1", "0.0.0.0", "127.1",
            "localhost.", "printer.local.", "0x7f000001", "0177.0.0.1", "2130706433"})
        EXPECT_TRUE(xnote::net::isLocalHost(host)) << host;
    for (const char* host: {"example.org", "example.org.", "0x.example.org", "192.0.2.1", "2001:db8::1"})
        EXPECT_FALSE(xnote::net::isLocalHost(host)) << host;
}

TEST(NetUrl, EncodeOfAQueryValue) {
    EXPECT_EQ(xnote::net::encode("a b&c=d/é"), "a%20b%26c%3Dd%2F%C3%A9");
    EXPECT_EQ(xnote::net::encode("A-z_0.9~"), "A-z_0.9~");
}
