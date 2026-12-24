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
##  @file Listener.cpp

File Description:
##  The second listener: token, origin, host, content type
\**************************************************************/

#include "xnote/mcp/Listener.hpp"
#include <gtest/gtest.h>
#include <httplib.h>
#include <string>

TEST(McpListener, OffUntilStartedAndTokenRenewed)
{
    xnote::mcp::Listener listener;
    const xnote::mcp::Handle echo = [](const std::string_view message) {return std::optional<std::string>(std::string(message));};

    EXPECT_EQ(listener.getPort(), 0);
    EXPECT_TRUE(listener.getToken().empty());
    listener.start(0, echo);

    const std::string first = listener.getToken();

    EXPECT_EQ(first.size(), 64u);
    listener.start(0, echo);
    EXPECT_NE(listener.getToken(), first);
    listener.stop();
    EXPECT_EQ(listener.getPort(), 0);
}

TEST(McpListener, OnlyTheTokenWithoutOriginPasses)
{
    xnote::mcp::Listener listener;

    listener.start(0, [](const std::string_view message) {return std::optional<std::string>(std::string(message));});

    httplib::Client client("127.0.0.1", listener.getPort());
    const httplib::Headers good = {{"Authorization", "Bearer " + listener.getToken()}};
    const httplib::Result ok = client.Post("/mcp", good, "{}", "application/json");

    ASSERT_TRUE(ok);
    EXPECT_EQ(ok->status, 200);
    EXPECT_EQ(ok->body, "{}");
    EXPECT_EQ(client.Post("/mcp", "{}", "application/json")->status, 401);
    EXPECT_EQ(client.Post("/mcp", {{"Authorization", "Bearer 0"}}, "{}", "application/json")->status, 401);
    EXPECT_EQ(client.Post("/mcp", {{"Authorization", "Bearer " + listener.getToken()}, {"Origin", "http://example.org"}}, "{}", "application/json")->status, 403);
    EXPECT_EQ(client.Post("/mcp", good, "{}", "text/plain")->status, 415);
}
