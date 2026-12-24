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
##  @file Answer.cpp

File Description:
##  Tests of the Profiler answers and of the one-page sheet
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/profiler/answer/Answer.hpp"
#include "xnote/storage/StorageType.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <string>
#include <vector>

namespace {

xnote::storage::Record record(const std::string& id, const std::string& data)
{
    xnote::storage::Record out;

    out.id = id;
    out.data = data;
    return out;
}

bool has(const std::string& text, const std::string_view part)
{
    return text.find(part) != std::string::npos;
}

xnote::profiler::Dossier dossier(void)
{
    return xnote::profiler::Dossier(
        {record("ada", R"({"type":"person","name":"Ada Example","born":"1981-06-14","attrs":[{"key":"job","value":"clerk","date":"2020-01-01","source":"s1"},{"key":"job","value":"director","date":"2025-01-01","source":"s2"}]})"),
            record("firm", R"({"type":"org","name":"Example Freight"})")},
        {record("r1", R"({"from":"ada","to":"firm","type":"works_for","since":"2020","source":"s1"})")},
        {record("e1", R"({"date":"2026-01-05","title":"Audit","entities":["ada"],"source":"s2"})")},
        {record("s1", R"({"title":"Register","reliability":"verified"})"), record("s2", R"({"title":"Forum","reliability":"rumor"})")});
}

} // namespace

TEST(ProfilerAnswer, reads_the_kind_of_a_question)
{
    EXPECT_EQ(xnote::profiler::questionKind("date de naissance"), "birth");
    EXPECT_EQ(xnote::profiler::questionKind("how old"), "age");
    EXPECT_EQ(xnote::profiler::questionKind("phone number"), "phone");
    EXPECT_EQ(xnote::profiler::questionKind("employeur"), "employer");
    EXPECT_EQ(xnote::profiler::questionKind("zzz"), "generic");
}

TEST(ProfilerAnswer, gives_the_current_value_with_the_one_before)
{
    const xnote::profiler::Dossier base = dossier();
    const std::string job = xnote::profiler::answer(base, *base.entity("ada"), "job", "2026-12-24");
    const std::string employer = xnote::profiler::answer(base, *base.entity("ada"), "employer", "2026-12-24");

    EXPECT_TRUE(has(job, "director")) << job;
    EXPECT_TRUE(has(job, "clerk")) << job;
    EXPECT_TRUE(has(job, "rumor")) << job;
    EXPECT_TRUE(has(employer, "Example Freight")) << employer;
}

TEST(ProfilerAnswer, the_sheet_holds_the_links_and_the_sources)
{
    const xnote::profiler::Dossier base = dossier();
    const std::string sheet = xnote::profiler::sheet(base, *base.entity("ada"), "2026-12-24");

    EXPECT_TRUE(has(sheet, "Example Freight")) << sheet;
    EXPECT_TRUE(has(sheet, "Audit")) << sheet;
    EXPECT_TRUE(has(sheet, "Register")) << sheet;
    EXPECT_TRUE(has(sheet, "\"age\":45")) << sheet;
    EXPECT_EQ(base.entity("nobody"), nullptr);
}
