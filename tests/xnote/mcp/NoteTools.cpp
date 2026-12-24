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
##  @file NoteTools.cpp

File Description:
##  Protocol messages and the mode rules of the tools, on a fake dispatch
\**************************************************************/

#include "xnote/mcp/NoteTools.hpp"
#include "xnote/mcp/Protocol.hpp"
#include <gtest/gtest.h>
#include <string>
#include <vector>

namespace {

struct Fake {
    std::vector<xnote::server::Request> requests;
    std::vector<xnote::mcp::Call> calls;
    std::vector<xnote::mcp::Proposal> proposals;
    xnote::server::Response answer;
    xnote::mcp::Services services;

    Fake()
    {
        this->answer.body = "{\"data\":{\"id\":\"p1\",\"rev\":3,\"data\":{\"title\":\"Buoys\",\"body\":\"text\",\"tags\":[\"sea\"]}},\"rev\":3}";
        this->services.dispatch = [this](xnote::server::Request& request) {
            this->requests.push_back(request);
            return this->answer;
        };
        this->services.log = [this](const xnote::mcp::Call& call) {this->calls.push_back(call);};
        this->services.propose = [this](const xnote::mcp::Proposal& proposal) {
            this->proposals.push_back(proposal);
            return static_cast<std::int64_t>(this->proposals.size());
        };
    }
};

xnote::mcp::Scope scope(const xnote::mcp::Mode mode, const bool sensitive = false)
{
    return {"main", mode, "helper", sensitive};
}

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

}

TEST(McpProtocol, InitializeListAndUnknownMethod)
{
    Fake fake;
    const xnote::mcp::Scope read = scope(xnote::mcp::Mode::Read);
    xnote::mcp::NoteTools tools(read, fake.services);

    EXPECT_TRUE(has(*xnote::mcp::Protocol::handle(R"j({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-03-26"}})j", tools), "\"protocolVersion\":\"2025-03-26\""));
    EXPECT_FALSE(xnote::mcp::Protocol::handle(R"j({"jsonrpc":"2.0","method":"notifications/initialized"})j", tools).has_value());
    EXPECT_TRUE(has(*xnote::mcp::Protocol::handle(R"j({"jsonrpc":"2.0","id":"a","method":"nope"})j", tools), "-32601"));
    EXPECT_TRUE(has(*xnote::mcp::Protocol::handle("not json", tools), "-32700"));
}

TEST(McpNoteTools, AToolOutsideTheModeDoesNotExist)
{
    Fake fake;
    const xnote::mcp::Scope append = scope(xnote::mcp::Mode::Append);
    xnote::mcp::NoteTools tools(append, fake.services);

    EXPECT_TRUE(has(tools.list(), "append_note"));
    EXPECT_FALSE(has(tools.list(), "read_page"));
    EXPECT_FALSE(tools.call("read_page", R"j({"id":"p1"})j").has_value());
    EXPECT_TRUE(fake.requests.empty());
    ASSERT_EQ(fake.calls.size(), 1u);
    EXPECT_EQ(fake.calls.front().result, "refused");
}

TEST(McpNoteTools, AWriteInReadModeSaysReadOnly)
{
    Fake fake;
    const xnote::mcp::Scope read = scope(xnote::mcp::Mode::Read);
    xnote::mcp::NoteTools tools(read, fake.services);
    const std::optional<xnote::mcp::Reply> reply = tools.call("write_page", R"j({"title":"a","body":"b"})j");

    ASSERT_TRUE(reply.has_value());
    EXPECT_TRUE(reply->error);
    EXPECT_EQ(reply->text, "read-only active");
}

TEST(McpNoteTools, EveryRequestIsTaggedAiAndASensitiveBaseGivesTheNotice)
{
    Fake fake;
    const xnote::mcp::Scope full = scope(xnote::mcp::Mode::Full, true);
    xnote::mcp::NoteTools tools(full, fake.services);
    const std::optional<xnote::mcp::Reply> reply = tools.call("read_page", R"j({"id":"p1"})j");

    ASSERT_TRUE(reply.has_value());
    EXPECT_TRUE(has(reply->text, "# Buoys"));
    EXPECT_TRUE(has(reply->text, "sensitive"));
    ASSERT_EQ(fake.requests.size(), 1u);
    EXPECT_TRUE(fake.requests.front().ai);
    EXPECT_EQ(fake.requests.front().path, "/api/v1/b/main/pages/p1");
}

TEST(McpNoteTools, APathIsNeverBuiltFromABadId)
{
    Fake fake;
    const xnote::mcp::Scope full = scope(xnote::mcp::Mode::Full);
    xnote::mcp::NoteTools tools(full, fake.services);
    const std::optional<xnote::mcp::Reply> reply = tools.call("read_page", R"j({"id":"../settings"})j");

    ASSERT_TRUE(reply.has_value());
    EXPECT_TRUE(reply->error);
    EXPECT_TRUE(fake.requests.empty());
}

TEST(McpNoteTools, AProposalNeverEchoesThePage)
{
    Fake fake;
    const xnote::mcp::Scope propose = scope(xnote::mcp::Mode::Propose);
    xnote::mcp::NoteTools tools(propose, fake.services);
    const std::optional<xnote::mcp::Reply> reply = tools.call("propose_edit", R"j({"id":"p1","body":"new"})j");

    ASSERT_TRUE(reply.has_value());
    EXPECT_FALSE(has(reply->text, "Buoys"));
    ASSERT_EQ(fake.proposals.size(), 1u);
    EXPECT_EQ(fake.proposals.front().before, "text");
    EXPECT_EQ(fake.proposals.front().rev, 3u);
    EXPECT_EQ(fake.proposals.front().author, "helper");
    EXPECT_EQ(fake.calls.front().result, "inbox");
}
