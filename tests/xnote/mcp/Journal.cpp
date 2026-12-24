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
##  @file Journal.cpp

File Description:
##  Call log and inbox on a migrated in-memory base
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/Schema.hpp"
#include "xnote/mcp/Journal.hpp"
#include "tools/ExpectCode.hpp"
#include <gtest/gtest.h>
#include <sqlite3.h>
#include <string>

namespace {

class JournalTest: public ::testing::Test {
    protected:
        sqlite3* _db = nullptr;

        void SetUp(void) override
        {
            ASSERT_EQ(sqlite3_open(":memory:", &this->_db), SQLITE_OK);
            (void)xnote::storage::Schema::migrate(this->_db);
        };
        void TearDown(void) override {sqlite3_close_v2(this->_db);};
};

xnote::mcp::Proposal proposal(const std::string& title)
{
    xnote::mcp::Proposal out;

    out.author = "helper";
    out.kind = "create";
    out.title = title;
    out.after = "body";
    out.tags = {"a", "b"};
    return out;
}

}

TEST_F(JournalTest, NewestCallFirstAndTheLogIsCapped)
{
    for (int i = 0; i < 1005; ++i)
        xnote::mcp::Journal::log(this->_db, {0, i, "search", std::to_string(i), "read", "ok", ""});

    EXPECT_EQ(xnote::mcp::Journal::calls(this->_db, 5000).size(), 1000u);
    EXPECT_EQ(xnote::mcp::Journal::calls(this->_db, 1).front().args, "1004");
}

TEST_F(JournalTest, ProposalRoundTripAndResolveOnce)
{
    const std::int64_t id = xnote::mcp::Journal::add(this->_db, proposal("one"));

    xnote::mcp::Journal::resolve(this->_db, id, "refused", "body");
    xnote::mcp::Journal::resolve(this->_db, id, "accepted", "other");

    const std::optional<xnote::mcp::Proposal> found = xnote::mcp::Journal::get(this->_db, id);

    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->status, "refused");
    EXPECT_EQ(found->after, "body");
    EXPECT_EQ(found->tags.size(), 2u);
    EXPECT_FALSE(xnote::mcp::Journal::get(this->_db, id + 1).has_value());
}

TEST_F(JournalTest, ThePendingProposalsAreBounded)
{
    for (int i = 0; i < 200; ++i)
        (void)xnote::mcp::Journal::add(this->_db, proposal(std::to_string(i)));

    (void)tests::tools::expectCode([this]() {(void)xnote::mcp::Journal::add(this->_db, proposal("over"));}, utils::exception::ExternalCode::McpInboxFull);
    EXPECT_EQ(xnote::mcp::Journal::proposals(this->_db).size(), 200u);
}
