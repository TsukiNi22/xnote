/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file Aliases.cpp

File Description:
##  Unit tests of the aliases: themes, generation, duplicates, validation
\**************************************************************/

#include "xnote/install/FakeOpener.hpp"
#include "xnote/install/Aliases.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <string>
#include <vector>
#include <set>

using utils::exception::ExternalCode;
using xnote::install::Aliases;

namespace {

xnote::install::Dice first(void)
{
    return [](const std::uint64_t bound) {
        EXPECT_GT(bound, 0U);
        return std::uint64_t{0};
    };
}

xnote::install::Dice last(void)
{
    return [](const std::uint64_t bound) {return bound - 1;};
}

} // namespace

TEST(Aliases, Themes) {
    const std::vector<std::string> themes = Aliases::themes();

    EXPECT_EQ(themes, (std::vector<std::string>{"animals", "objects", "plants", "minerals"}));
    for (const std::string& theme: themes)
        EXPECT_TRUE(Aliases::isTheme(theme));
    EXPECT_FALSE(Aliases::isTheme(""));
    EXPECT_FALSE(Aliases::isTheme("colors"));
}

TEST(Aliases, GenerateByTheme) {
    EXPECT_EQ(Aliases::generate("animals", {}, first()), "Otter");
    EXPECT_EQ(Aliases::generate("objects", {}, first()), "Lantern");
    EXPECT_EQ(Aliases::generate("plants", {}, first()), "Fern");
    EXPECT_EQ(Aliases::generate("minerals", {}, first()), "Quartz");
    EXPECT_EQ(Aliases::generate("animals", {}, last()), "Narwhal");
}

TEST(Aliases, GeneratedAliasesAreValid) {
    for (const std::string& theme: Aliases::themes()) {
        for (std::uint64_t i = 0; i < 24; i++) {
            const std::string alias = Aliases::generate(theme, {}, [i](const std::uint64_t bound) {return i % bound;});

            EXPECT_NO_THROW(Aliases::checkAlias(alias)) << alias;
        }
    }
}

TEST(Aliases, AnyThemeWhenEmpty) {
    const std::string alias = Aliases::generate("", {}, last());

    EXPECT_EQ(alias, "Marble");
}

TEST(Aliases, FreeWordFirst) {
    EXPECT_EQ(Aliases::generate("animals", {"Otter"}, first()), "Heron");
    EXPECT_EQ(Aliases::generate("animals", {"Otter", "Heron"}, first()), "Badger");
}

TEST(Aliases, NumberedWhenEveryWordIsTaken) {
    std::set<std::string> taken;

    for (std::uint64_t i = 0; i < 24; i++)
        taken.insert(Aliases::generate("animals", taken, first()));
    EXPECT_EQ(taken.size(), 24U);
    EXPECT_EQ(Aliases::generate("animals", taken, first()), "Otter (2)");
    taken.insert("Otter (2)");
    EXPECT_EQ(Aliases::generate("animals", taken, first()), "Otter (3)");
}

TEST(Aliases, UnknownTheme) {
    tests::install::expectCode([] {(void)Aliases::generate("colors", {}, first());}, ExternalCode::ApiBadRequest);
}

TEST(Aliases, Unique) {
    EXPECT_EQ(Aliases::unique("Otter", {}), "Otter");
    EXPECT_EQ(Aliases::unique("Otter", {"Otter"}), "Otter (2)");
    EXPECT_EQ(Aliases::unique("Otter", {"Otter", "Otter (2)"}), "Otter (3)");
    EXPECT_EQ(Aliases::unique("Otter", {"Otter (2)"}), "Otter");
    EXPECT_EQ(Aliases::unique("Otter (2)", {"Otter (2)"}), "Otter (2) (2)");
}

TEST(Aliases, CheckAlias) {
    EXPECT_NO_THROW(Aliases::checkAlias("Otter"));
    EXPECT_NO_THROW(Aliases::checkAlias("Otter (2)"));
    EXPECT_NO_THROW(Aliases::checkAlias("a-b_c 9"));
    EXPECT_NO_THROW(Aliases::checkAlias(std::string(48, 'a')));
    for (const std::string bad: {std::string(""), std::string(49, 'a'), std::string(" Otter"), std::string("Otter "), std::string("Ot/ter"), std::string("Ot\tter"), std::string("Loutre\xc3\xa9"), std::string("a.b"), std::string("<b>")})
        tests::install::expectCode([bad] {Aliases::checkAlias(bad);}, ExternalCode::InstallInvalidAlias);
}

TEST(Aliases, CheckDisplayName) {
    EXPECT_NO_THROW(Aliases::checkDisplayName("Holiday photos"));
    EXPECT_NO_THROW(Aliases::checkDisplayName("Caf\xc3\xa9 notes"));
    EXPECT_NO_THROW(Aliases::checkDisplayName(std::string(128, 'a')));
    for (const std::string bad: {std::string(""), std::string(129, 'a'), std::string("a\nb"), std::string("a\x7f""b"), std::string("a\x01""b")})
        tests::install::expectCode([bad] {Aliases::checkDisplayName(bad);}, ExternalCode::InstallInvalidAlias);
}

TEST(Aliases, RandomDiceStaysInRange) {
    const xnote::install::Dice dice = Aliases::randomDice();
    std::set<std::uint64_t> seen;

    for (int i = 0; i < 200; i++) {
        const std::uint64_t value = dice(5);

        EXPECT_LT(value, 5U);
        seen.insert(value);
    }
    EXPECT_EQ(seen.size(), 5U);
    EXPECT_EQ(dice(1), 0U);
}
