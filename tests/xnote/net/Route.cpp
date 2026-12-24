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
##  @file Route.cpp

File Description:
##  Route
\**************************************************************/

#include "xnote/api/Support.hpp"
#include "xnote/net/Route.hpp"
#include <gtest/gtest.h>
#include <string>

using utils::exception::ExternalCode;
using tests::api::expectCode;
namespace net = xnote::net;

/* ------------------------------- Settings ------------------------------- */

TEST(NetRoute, TorByDefault) {
    const net::Settings settings = net::readSettings("{}");

    EXPECT_EQ(settings.route, net::Route::Tor);
    EXPECT_FALSE(settings.scripts);
    EXPECT_FALSE(settings.lookups);
    EXPECT_EQ(net::readSettings("not json").route, net::Route::Tor);
    EXPECT_EQ(net::readSettings(R"({"route":"other"})").route, net::Route::Tor);
}

TEST(NetRoute, ProxyResolvesTheNamesItself) {
    EXPECT_EQ(net::readSettings(R"({"socks":"socks5://proxy.example:1080"})").socks, "socks5h://proxy.example:1080");
    EXPECT_EQ(net::readSettings(R"({"socks":"http://proxy.example:1080"})").socks, "");
    EXPECT_EQ(net::readSettings(R"({"socks":"socks5://proxy.example"})").socks, "");
}

TEST(NetRoute, KeyWrittenAsAFlagForTheInterface) {
    const net::Settings settings = net::readSettings(R"({"route":"direct","hibpKey":"fake-key","disabled":["hibp",3]})");

    EXPECT_EQ(net::writeSettings(settings, false).find("fake-key"), std::string::npos);
    EXPECT_NE(net::writeSettings(settings, false).find("\"hasHibpKey\":true"), std::string::npos);
    EXPECT_EQ(net::readSettings(net::writeSettings(settings, true)).hibpKey, "fake-key");
    ASSERT_EQ(settings.disabled.size(), 1U);
}

/* ------------------------------- Policy ------------------------------- */

TEST(NetRoute, DirectRouteIsConfirmed) {
    const net::Settings before;
    net::Settings after;

    after.route = net::Route::Direct;
    expectCode([&] {net::checkChange(before, after, 0, {});}, ExternalCode::NetConfirmationRequired);
    EXPECT_NO_THROW(net::checkChange(before, after, 0, {true, false}));
    expectCode([&] {net::checkChange(before, after, 1, {true, false});}, ExternalCode::NetConfirmationRequired);
    EXPECT_NO_THROW(net::checkChange(before, after, 1, {true, true}));
}

TEST(NetRoute, SensitiveBaseStaysOffUntilEnabled) {
    net::Settings settings;

    expectCode([&] {net::checkRun(settings, 2, {true, true});}, ExternalCode::NetDisabled);
    settings.lookups = true;
    EXPECT_NO_THROW(net::checkRun(settings, 2, {}));
    expectCode([&] {net::checkChange({}, settings, 2, {});}, ExternalCode::NetConfirmationRequired);
}

TEST(NetRoute, DirectRunOfAProtectedBaseIsConfirmed) {
    net::Settings settings;

    settings.route = net::Route::Direct;
    EXPECT_NO_THROW(net::checkRun(settings, 0, {}));
    expectCode([&] {net::checkRun(settings, 1, {});}, ExternalCode::NetConfirmationRequired);
    EXPECT_NO_THROW(net::checkRun(settings, 1, {true, false}));
}
