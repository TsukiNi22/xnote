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
##  @file Text.cpp

File Description:
##  Tests of the UTF-8 helpers of the terminal UI
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/term/Text.hpp"
#include <gtest/gtest.h>
#include <string>

namespace text = xnote::tty::text;

TEST(TtyText, DecodeAndEncodeRoundTrip) {
    const std::string text = "a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80"; // a é € 😀
    const std::u32string points = text::decode_all(text);

    ASSERT_EQ(points.size(), 4U);
    EXPECT_EQ(points[1], U'é');
    EXPECT_EQ(points[3], U'\U0001F600');
    EXPECT_EQ(text::encode_all(points), text);
}

TEST(TtyText, MalformedBytesGiveTheReplacementCharacter) {
    std::size_t pos = 0;

    EXPECT_EQ(text::decode("\xFF", pos), U'�');
    EXPECT_EQ(pos, 1U);
    pos = 0;
    EXPECT_EQ(text::decode("\xE2\x82", pos), U'�'); // cut sequence
    EXPECT_EQ(pos, 1U);
    pos = 0;
    EXPECT_EQ(text::decode("\xC0\x80", pos), U'�'); // overlong
    pos = 0;
    EXPECT_EQ(text::decode("\xED\xA0\x80", pos), U'�'); // a surrogate
}

TEST(TtyText, EncodeRefusesNonScalarValues) {
    std::string out;

    text::encode(0xD800, out);
    text::encode(0x110000, out);
    EXPECT_EQ(out, "\xEF\xBF\xBD\xEF\xBF\xBD");
}

TEST(TtyText, Widths) {
    EXPECT_EQ(text::width(U'a'), 1);
    EXPECT_EQ(text::width(U'́'), 0); // combining
    EXPECT_EQ(text::width(U'中'), 2); // CJK
    EXPECT_EQ(text::width(U'\U0001F600'), 2);
    EXPECT_EQ(text::width(U'\n'), 0);
    EXPECT_EQ(text::cells("ab\xE4\xB8\xAD"), 4);
}

TEST(TtyText, FitCutsWithAnEllipsis) {
    EXPECT_EQ(text::fit("hello", 10), "hello");
    EXPECT_EQ(text::fit("hello world", 6), "hello\xE2\x80\xA6");
    EXPECT_EQ(text::fit("hello", 0), "");
    EXPECT_EQ(text::cells(text::fit("\xE4\xB8\xAD\xE4\xB8\xAD\xE4\xB8\xAD", 4)), 3); // a wide character is never cut in two
}

TEST(TtyText, PadFillsToTheExactWidth) {
    EXPECT_EQ(text::pad("ab", 5), "ab   ");
    EXPECT_EQ(text::pad("ab", 5, true), "   ab");
    EXPECT_EQ(text::cells(text::pad("abcdefgh", 5)), 5);
}

TEST(TtyText, WrapBreaksAtSpacesAndNewlines) {
    const std::vector<std::string> lines = text::wrap("one two three\nfour", 7);

    ASSERT_EQ(lines.size(), 3U);
    EXPECT_EQ(lines[0], "one two");
    EXPECT_EQ(lines[1], "three");
    EXPECT_EQ(lines[2], "four");
}

TEST(TtyText, WrapCutsALongWordAndKeepsBlankLines) {
    const std::vector<std::string> lines = text::wrap("abcdefghij\n\nx", 4);

    ASSERT_EQ(lines.size(), 5U);
    EXPECT_EQ(lines[0], "abcd");
    EXPECT_EQ(lines[2], "ij");
    EXPECT_EQ(lines[3], "");
    EXPECT_EQ(lines[4], "x");
    EXPECT_EQ(text::wrap("", 10).size(), 1U);
}
