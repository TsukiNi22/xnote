/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file Strings.cpp

File Description:
##  Tests of the English and French texts of the terminal UI
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/Strings.hpp"
#include <gtest/gtest.h>

using xnote::tty::Lang;
using xnote::tty::Strings;

TEST(TtyStrings, BothLanguagesHaveTheSameKeys) {
    EXPECT_EQ(Strings::keys(Lang::En), Strings::keys(Lang::Fr));
    EXPECT_GT(Strings::keys(Lang::En).size(), 60U);
}

TEST(TtyStrings, NoTextIsEmptyOrEqualToItsKey) {
    for (const Lang lang: {Lang::En, Lang::Fr})
        for (const std::string& key: Strings::keys(lang)) {
            EXPECT_FALSE(Strings::get(lang, key).empty()) << key;
            if (key != "title") EXPECT_NE(Strings::get(lang, key), key);
        }
}

TEST(TtyStrings, FrenchDiffersFromEnglish) {
    EXPECT_EQ(Strings::get(Lang::En, "k.quit"), "quit");
    EXPECT_EQ(Strings::get(Lang::Fr, "k.quit"), "quitter");
}

TEST(TtyStrings, FormatReplacesEveryMarker) {
    EXPECT_EQ(Strings::format(Lang::En, "unlock.remaining", {{"n", "3"}}), "Wrong passphrase. 3 attempts left before the base is destroyed.");
    EXPECT_EQ(Strings::format(Lang::En, "toosmall", {{"w", "40"}, {"h", "10"}}), "Terminal too small: 40x10 needed");
    EXPECT_EQ(Strings::format(Lang::En, "k.quit", {{"n", "3"}}), "quit"); // an unused value
}

TEST(TtyStrings, TheMarkersOfBothLanguagesMatch) {
    for (const std::string& key: Strings::keys(Lang::En)) {
        for (const char* marker: {"{n}", "{w}", "{h}", "{why}", "{editor}"})
            EXPECT_EQ(Strings::get(Lang::En, key).find(marker) != std::string::npos, Strings::get(Lang::Fr, key).find(marker) != std::string::npos) << key << " " << marker;
    }
}

TEST(TtyStrings, AnUnknownKeyIsItsOwnText) {
    EXPECT_EQ(Strings::get(Lang::En, "no.such.key"), "no.such.key");
}

TEST(TtyStrings, LanguageCodes) {
    Lang lang = Lang::En;

    EXPECT_TRUE(Strings::parse("fr_FR.UTF-8", lang));
    EXPECT_EQ(lang, Lang::Fr);
    EXPECT_TRUE(Strings::parse("en-US", lang));
    EXPECT_EQ(lang, Lang::En);
    EXPECT_FALSE(Strings::parse("de", lang));
    EXPECT_EQ(lang, Lang::En);
    EXPECT_STREQ(Strings::code(Lang::Fr), "fr");
}
