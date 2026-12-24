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
##  @file Date.cpp

File Description:
##  Tests of the Profiler dates: ages and the "go to" box
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/profiler/date/Date.hpp"
#include <gtest/gtest.h>
#include <optional>

namespace date = xnote::profiler::date;

TEST(ProfilerDate, parse_takes_existing_days_only)
{
    EXPECT_EQ(date::format(*date::parse("1981")), "1981-01-01");
    EXPECT_EQ(date::format(*date::parse("2024-02-29")), "2024-02-29");
    EXPECT_FALSE(date::parse("2021-02-30"));
    EXPECT_FALSE(date::parse("14/06/1981"));
    EXPECT_FALSE(date::parse(""));
}

TEST(ProfilerDate, age_changes_on_the_birthday)
{
    EXPECT_EQ(date::ageAt("1981-06-14", "2026-06-13"), std::optional<int>(44));
    EXPECT_EQ(date::ageAt("1981-06-14", "2026-06-14"), std::optional<int>(45));
    EXPECT_FALSE(date::ageAt("1981-06-14", "1980-01-01"));
    EXPECT_FALSE(date::ageAt("", "2026-01-01"));
}

TEST(ProfilerDate, go_to_reads_ages_months_and_decades)
{
    const date::Goto age = date::parseGoto("18 ans", "1981-06-14", "2026-12-24");
    const date::Goto month = date::parseGoto("mars 2021", "", "2026-12-24");
    const date::Goto decade = date::parseGoto("années 1990", "", "2026-12-24");

    EXPECT_TRUE(age.ok);
    EXPECT_EQ(age.date, "1999-06-14");
    EXPECT_EQ(age.value, std::optional<int>(18));
    EXPECT_EQ(month.date, "2021-03-01");
    EXPECT_EQ(month.level, "month");
    EXPECT_EQ(decade.date, "1990-01-01");
    EXPECT_EQ(decade.level, "decade");
    EXPECT_EQ(date::parseGoto("2019", "", "2026-12-24").level, "year");
    EXPECT_EQ(date::parseGoto("today", "", "2026-12-24").date, "2026-12-24");
}

TEST(ProfilerDate, go_to_tells_why_it_fails)
{
    EXPECT_EQ(date::parseGoto("  ", "", "2026-12-24").reason, "empty");
    EXPECT_EQ(date::parseGoto("birth", "", "2026-12-24").reason, "no-born");
    EXPECT_EQ(date::parseGoto("18 years", "", "2026-12-24").reason, "no-born");
    EXPECT_EQ(date::parseGoto("somewhere", "", "2026-12-24").reason, "unknown");
}
