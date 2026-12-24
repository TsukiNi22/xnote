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
##  @file Text.cpp

File Description:
##  Tests of the Profiler text tool
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/profiler/text/Request.hpp"
#include "xnote/profiler/text/Rules.hpp"
#include "xnote/api/Support.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <string>

namespace {

namespace text = xnote::profiler::text;
using utils::exception::ExternalCode;

bool has(const std::string& value, const std::string_view part)
{
    return value.find(part) != std::string::npos;
}

text::Rule rule(const std::string& type)
{
    text::Rule out;

    out.id = type;
    out.type = type;
    return out;
}

} // namespace

TEST(ProfilerText, a_word_rule_replaces_and_tells_it)
{
    text::Rule word = rule("word");

    word.from = "asap";
    word.to = "as soon as possible";
    const text::Result result = text::apply("send it asap", {word});

    EXPECT_EQ(result.text, "send it as soon as possible");
    ASSERT_EQ(result.hits.size(), 1U);
    EXPECT_EQ(result.hits.front().rule, "word");
}

TEST(ProfilerText, a_rule_off_changes_nothing)
{
    text::Rule word = rule("word");

    word.from = "asap";
    word.to = "soon";
    word.on = false;
    EXPECT_EQ(text::apply("send it asap", {word}).text, "send it asap");
}

TEST(ProfilerText, a_bad_regex_is_an_error_of_its_rule)
{
    text::Rule regex = rule("regex");

    regex.from = "(";
    const text::Result result = text::apply("text", {regex});

    EXPECT_EQ(result.text, "text");
    ASSERT_EQ(result.errors.size(), 1U);
    EXPECT_EQ(result.errors.front().rule, "regex");
}

TEST(ProfilerText, a_request_runs_a_built_in_set)
{
    const std::string out = text::rewrite(R"({"text":"send it asap","set":"cleanup","mode":"correct"})");

    EXPECT_TRUE(has(out, "as soon as possible")) << out;
    EXPECT_TRUE(has(std::string(text::builtinSets()), "linkedin"));
}

TEST(ProfilerText, a_request_is_checked)
{
    for (const std::string_view bad: {"[]", R"({"mode":"both"})", R"({"text":"a","mode":"other"})", R"({"text":"a","set":"none"})", R"({"text":"a","rules":[1]})"})
        tests::api::expectCode([bad] {(void)text::rewrite(bad);}, ExternalCode::ProfilerInvalidRequest);
}
