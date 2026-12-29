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
##  @file KeyParser.cpp

File Description:
##  Tests of the keys read from the bytes of a terminal
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/term/KeyParser.hpp"
#include <gtest/gtest.h>
#include <string>

using xnote::tty::Key;
using xnote::tty::KeyCode;
using xnote::tty::KeyParser;

namespace {

std::vector<Key> parse(KeyParser& parser, const std::string& bytes)
{
    return parser.feed(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()));
}

Key one(const std::string& bytes)
{
    KeyParser parser;
    std::vector<Key> keys = parse(parser, bytes);

    if (keys.empty()) keys = parser.flush();
    return keys.empty() ? Key{} : keys[0];
}

} // namespace

TEST(TtyKeyParser, PlainCharactersAndUtf8) {
    KeyParser parser;
    const std::vector<Key> keys = parse(parser, "a\xC3\xA9\xE2\x82\xAC");

    ASSERT_EQ(keys.size(), 3U);
    EXPECT_EQ(keys[0].code, KeyCode::Char);
    EXPECT_EQ(keys[0].ch, U'a');
    EXPECT_EQ(keys[1].ch, U'é');
    EXPECT_EQ(keys[2].ch, U'€');
}

TEST(TtyKeyParser, ASplitUtf8CharacterWaitsForItsEnd) {
    KeyParser parser;

    EXPECT_TRUE(parse(parser, "\xE2\x82").empty());
    EXPECT_TRUE(parser.pending());
    const std::vector<Key> keys = parse(parser, "\xAC");

    ASSERT_EQ(keys.size(), 1U);
    EXPECT_EQ(keys[0].ch, U'€');
    EXPECT_FALSE(parser.pending());
}

TEST(TtyKeyParser, ALongPasteCutAnywhereGivesEveryCharacter) {
    std::string paste;

    for (int i = 0; i < 100; i++) paste += "a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80\t"; // a, e acute, euro, emoji, tab
    for (const std::size_t step: {std::size_t(1), std::size_t(2), std::size_t(3), std::size_t(255), std::size_t(256), paste.size()}) {
        KeyParser parser;
        std::size_t count = 0;

        for (std::size_t i = 0; i < paste.size(); i += step)
            for (const Key& key: parse(parser, paste.substr(i, step))) {
                const char32_t expected[5] = {U'a', U'\u00E9', U'\u20AC', U'\U0001F600', 0};

                if (count % 5 == 4) {EXPECT_EQ(key.code, KeyCode::Tab);}
                else {EXPECT_EQ(key.ch, expected[count % 5]);}
                count++;
            }
        EXPECT_EQ(count, 500U) << "step " << step;
        EXPECT_FALSE(parser.pending());
    }
}

TEST(TtyKeyParser, ControlKeys) {
    EXPECT_EQ(one("\r").code, KeyCode::Enter);
    EXPECT_EQ(one("\n").code, KeyCode::Enter);
    EXPECT_EQ(one("\t").code, KeyCode::Tab);
    EXPECT_EQ(one("\x7f").code, KeyCode::Backspace);
    EXPECT_EQ(one("\x08").code, KeyCode::Backspace);
    EXPECT_EQ(one("\x03").code, KeyCode::Interrupt);
    const Key save = one("\x13"); // Ctrl+S

    EXPECT_EQ(save.code, KeyCode::Char);
    EXPECT_EQ(save.ch, U's');
    EXPECT_TRUE(save.ctrl);
}

TEST(TtyKeyParser, ArrowsAndNavigation) {
    EXPECT_EQ(one("\x1b[A").code, KeyCode::Up);
    EXPECT_EQ(one("\x1b[B").code, KeyCode::Down);
    EXPECT_EQ(one("\x1b[C").code, KeyCode::Right);
    EXPECT_EQ(one("\x1b[D").code, KeyCode::Left);
    EXPECT_EQ(one("\x1bOA").code, KeyCode::Up); // application mode
    EXPECT_EQ(one("\x1b[H").code, KeyCode::Home);
    EXPECT_EQ(one("\x1b[F").code, KeyCode::End);
    EXPECT_EQ(one("\x1b[1~").code, KeyCode::Home);
    EXPECT_EQ(one("\x1b[4~").code, KeyCode::End);
    EXPECT_EQ(one("\x1b[3~").code, KeyCode::Delete);
    EXPECT_EQ(one("\x1b[5~").code, KeyCode::PageUp);
    EXPECT_EQ(one("\x1b[6~").code, KeyCode::PageDown);
    EXPECT_EQ(one("\x1b[Z").code, KeyCode::BackTab);
    EXPECT_EQ(one("\x1bOP").code, KeyCode::Help);
    EXPECT_EQ(one("\x1b[11~").code, KeyCode::Help);
}

TEST(TtyKeyParser, ModifiersOfAnArrow) {
    const Key key = one("\x1b[1;5A"); // Ctrl+Up

    EXPECT_EQ(key.code, KeyCode::Up);
    EXPECT_TRUE(key.ctrl);
    EXPECT_FALSE(key.alt);
    EXPECT_TRUE(one("\x1b[1;3C").alt);
}

TEST(TtyKeyParser, ALoneEscapeWaitsForTheFlush) {
    KeyParser parser;

    EXPECT_TRUE(parse(parser, "\x1b").empty());
    EXPECT_TRUE(parser.pending());
    const std::vector<Key> keys = parser.flush();

    ASSERT_EQ(keys.size(), 1U);
    EXPECT_EQ(keys[0].code, KeyCode::Escape);
    EXPECT_FALSE(parser.pending());
}

TEST(TtyKeyParser, ASequenceSplitOverTwoReads) {
    KeyParser parser;

    EXPECT_TRUE(parse(parser, "\x1b[").empty());
    const std::vector<Key> keys = parse(parser, "A");

    ASSERT_EQ(keys.size(), 1U);
    EXPECT_EQ(keys[0].code, KeyCode::Up);
}

TEST(TtyKeyParser, EscapeThenACharacterIsAlt) {
    const Key key = one("\x1b" "x");

    EXPECT_EQ(key.code, KeyCode::Char);
    EXPECT_EQ(key.ch, U'x');
    EXPECT_TRUE(key.alt);
}

TEST(TtyKeyParser, SeveralKeysInOneRead) {
    KeyParser parser;
    const std::vector<Key> keys = parse(parser, "j\x1b[Bk\r");

    ASSERT_EQ(keys.size(), 4U);
    EXPECT_EQ(keys[0].ch, U'j');
    EXPECT_EQ(keys[1].code, KeyCode::Down);
    EXPECT_EQ(keys[2].ch, U'k');
    EXPECT_EQ(keys[3].code, KeyCode::Enter);
}

TEST(TtyKeyParser, SgrMouse) {
    const Key click = one("\x1b[<0;12;5M");

    EXPECT_EQ(click.code, KeyCode::Mouse);
    EXPECT_EQ(click.button, xnote::tty::MOUSE_LEFT);
    EXPECT_EQ(click.x, 12);
    EXPECT_EQ(click.y, 5);
    EXPECT_EQ(one("\x1b[<64;1;1M").button, xnote::tty::MOUSE_WHEEL_UP);
    EXPECT_EQ(one("\x1b[<65;1;1M").button, xnote::tty::MOUSE_WHEEL_DOWN);
    EXPECT_EQ(one("\x1b[<0;12;5m").code, KeyCode::None); // the release is not a key
    EXPECT_EQ(one("\x1b[<32;12;5M").code, KeyCode::None); // a drag
}

TEST(TtyKeyParser, UnknownSequencesAreDropped) {
    KeyParser parser;
    const std::vector<Key> keys = parse(parser, "\x1b[99~a");

    ASSERT_EQ(keys.size(), 1U);
    EXPECT_EQ(keys[0].ch, U'a');
}

TEST(TtyKeyParser, AnUnfinishedLongSequenceIsDropped) {
    KeyParser parser;

    EXPECT_TRUE(parse(parser, "\x1b[" + std::string(100, '1')).empty());
    EXPECT_FALSE(parser.pending());
}

TEST(TtyKeyParser, SeveralEscapesInOneReadAreSeveralKeys) {
    KeyParser parser;
    const std::vector<Key> keys = parse(parser, "\x1b\x1b\x1b");

    ASSERT_EQ(keys.size(), 2U); // the last one may still start a sequence
    EXPECT_EQ(keys[0].code, KeyCode::Escape);
    EXPECT_EQ(keys[1].code, KeyCode::Escape);
    EXPECT_EQ(parser.flush().size(), 1U);
}
