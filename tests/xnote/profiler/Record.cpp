/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Record.cpp

File Description:
##  Tests of the Profiler records: checks and last change per value
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/profiler/record/Record.hpp"
#include "xnote/api/Support.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <string>

namespace {

namespace record = xnote::profiler::record;
using utils::exception::ExternalCode;

const std::string PERSON = R"({"type":"person","name":"Ada Example","attrs":[{"key":"job","value":"clerk","source":"s1"}]})";

bool has(const std::string& text, const std::string_view part)
{
    return text.find(part) != std::string::npos;
}

void refused(const std::string_view kind, const std::string_view data)
{
    tests::api::expectCode([kind, data] {(void)record::stored(kind, {}, data, "Ada", "2026-12-24");}, ExternalCode::ProfilerInvalidRecord);
}

} // namespace

TEST(ProfilerRecord, applies_to_the_records_of_a_profiler_only)
{
    EXPECT_TRUE(record::applies("profiler", "events"));
    EXPECT_FALSE(record::applies("notebook", "entities"));
    EXPECT_FALSE(record::applies("profiler", "findings"));
}

TEST(ProfilerRecord, each_new_value_gets_its_date_and_author)
{
    const std::string first = record::stored("entities", {}, PERSON, "Ada", "2026-01-01");
    const std::string same = record::stored("entities", first, PERSON, "Bob", "2026-12-24");
    const std::string changed = record::stored("entities", first, R"({"type":"person","name":"Ada Example","attrs":[{"key":"job","value":"director"}]})", "Bob", "2026-12-24");

    EXPECT_TRUE(has(first, "2026-01-01")) << first;
    EXPECT_TRUE(has(same, "2026-01-01")) << same;
    EXPECT_FALSE(has(same, "Bob")) << same;
    EXPECT_TRUE(has(changed, "2026-12-24")) << changed;
    EXPECT_TRUE(has(changed, "Bob")) << changed;
}

TEST(ProfilerRecord, a_value_by_language_is_kept)
{
    const std::string out = record::stored("entities", {}, R"({"type":"org","name":"Example","attrs":[{"key":"activity","value":{"en":"freight","fr":"fret"}}]})", "Ada", "2026-12-24");

    EXPECT_TRUE(has(out, "fret")) << out;
    refused("entities", R"({"type":"org","name":"Example","attrs":[{"key":"activity","value":{"en":1}}]})");
}

TEST(ProfilerRecord, refuses_what_it_cannot_read)
{
    refused("entities", "[]");
    refused("entities", R"({"type":"person"})");
    refused("entities", R"({"type":"alien","name":"Example"})");
    refused("entities", R"({"type":"person","name":"Example","born":"June"})");
    refused("relations", R"({"from":"a","to":"a","type":"knows"})");
    refused("events", R"({"date":"2026-01-01","time":"25:00"})");
    refused("sources", R"({"title":"Register","reliability":"sure"})");
}
