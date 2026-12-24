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
##  @file Control.cpp

File Description:
##  Control
\**************************************************************/

#include "xnote/net/tor/Control.hpp"
#include <gtest/gtest.h>
#include <optional>

/* ------------------------------- Control port ------------------------------- */

TEST(TorControl, PortsOfLoopbackOnly) {
    EXPECT_EQ(xnote::net::tor::controlPort("PORT=127.0.0.1:9051\n"), 9051);
    EXPECT_EQ(xnote::net::tor::socksPort("250-net/listeners/socks=\"127.0.0.1:9050\"\r\n250 OK\r\n"), 9050);
    EXPECT_EQ(xnote::net::tor::controlPort("PORT=192.0.2.1:9051"), std::nullopt);
    EXPECT_EQ(xnote::net::tor::controlPort("PORT=127.0.0.1:0"), std::nullopt);
    EXPECT_EQ(xnote::net::tor::socksPort("250 OK\r\n"), std::nullopt);
}

TEST(TorControl, BootstrapProgress) {
    EXPECT_EQ(xnote::net::tor::progress("250-status/bootstrap-phase=NOTICE BOOTSTRAP PROGRESS=45 TAG=x\r\n"), 45);
    EXPECT_EQ(xnote::net::tor::progress("250 OK\r\n"), 0);
}

TEST(TorControl, EndOfAReply) {
    EXPECT_EQ(xnote::net::tor::ended("250-a=b\r\n250 OK\r\n"), true);
    EXPECT_EQ(xnote::net::tor::ended("515 Bad authentication\r\n"), false);
    EXPECT_EQ(xnote::net::tor::ended("250-a=b\r\n"), std::nullopt);
    EXPECT_EQ(xnote::net::tor::ended("250 OK"), std::nullopt);
}
