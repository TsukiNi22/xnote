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
##  @file TextEditor.cpp

File Description:
##  Tests of the in-terminal text editor
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/editor/TextEditor.hpp"
#include <gtest/gtest.h>
#include <string>

using xnote::tty::EditResult;
using xnote::tty::Key;
using xnote::tty::KeyCode;
using xnote::tty::TextEditor;

namespace {

void type(TextEditor& editor, const std::string& text)
{
    for (const char c: text) {
        Key key;

        if (c == '\n') key.code = KeyCode::Enter;
        else {key.code = KeyCode::Char; key.ch = static_cast<char32_t>(c);}
        (void)editor.handle(key);
    }
}

EditResult press(TextEditor& editor, const KeyCode code, const char32_t ch = 0, const bool ctrl = false)
{
    Key key;

    key.code = code;
    key.ch = ch;
    key.ctrl = ctrl;
    return editor.handle(key);
}

} // namespace

TEST(TtyTextEditor, StartsEmptyAndClean) {
    TextEditor editor;

    EXPECT_EQ(editor.text(), "");
    EXPECT_FALSE(editor.dirty());
    EXPECT_EQ(editor.lineCount(), 1U);
}

TEST(TtyTextEditor, TypingAndEnter) {
    TextEditor editor;

    type(editor, "Title\n\nbody");
    EXPECT_EQ(editor.text(), "Title\n\nbody");
    EXPECT_TRUE(editor.dirty());
    EXPECT_EQ(editor.lineCount(), 3U);
}

TEST(TtyTextEditor, SetPlacesTheCaretAtTheEnd) {
    TextEditor editor;

    editor.set("a\r\nb\tc");
    EXPECT_EQ(editor.text(), "a\nb\tc"); // the tab stays
    EXPECT_EQ(editor.line(), 1U);
    EXPECT_EQ(editor.column(), 3U);
    EXPECT_FALSE(editor.dirty());
}

TEST(TtyTextEditor, TheTabKeyWritesATab) {
    TextEditor editor;

    editor.set("a");
    (void)press(editor, KeyCode::Tab);
    EXPECT_EQ(editor.text(), "a\t");
    EXPECT_TRUE(editor.dirty());
}

TEST(TtyTextEditor, BackspaceJoinsLines) {
    TextEditor editor;

    editor.set("ab\ncd");
    (void)press(editor, KeyCode::Home);
    (void)press(editor, KeyCode::Backspace);
    EXPECT_EQ(editor.text(), "abcd");
    EXPECT_EQ(editor.column(), 2U);
    (void)press(editor, KeyCode::Backspace);
    EXPECT_EQ(editor.text(), "acd");
}

TEST(TtyTextEditor, DeleteJoinsLines) {
    TextEditor editor;

    editor.set("ab\ncd");
    (void)press(editor, KeyCode::Up);
    (void)press(editor, KeyCode::End);
    (void)press(editor, KeyCode::Delete);
    EXPECT_EQ(editor.text(), "abcd");
}

TEST(TtyTextEditor, ArrowsMoveAndWrapBetweenLines) {
    TextEditor editor;

    editor.set("ab\ncd");
    (void)press(editor, KeyCode::Up);
    EXPECT_EQ(editor.line(), 0U);
    EXPECT_EQ(editor.column(), 2U);
    (void)press(editor, KeyCode::Right); // to the next line
    EXPECT_EQ(editor.line(), 1U);
    EXPECT_EQ(editor.column(), 0U);
    (void)press(editor, KeyCode::Left);
    EXPECT_EQ(editor.line(), 0U);
    (void)press(editor, KeyCode::Down);
    (void)press(editor, KeyCode::Down); // the last line: stays
    EXPECT_EQ(editor.line(), 1U);
}

TEST(TtyTextEditor, UnicodeIsEditedByCodePoint) {
    TextEditor editor;
    Key key;

    key.code = KeyCode::Char;
    key.ch = U'é';
    (void)editor.handle(key);
    key.ch = U'中';
    (void)editor.handle(key);
    EXPECT_EQ(editor.text(), "\xC3\xA9\xE4\xB8\xAD");
    (void)press(editor, KeyCode::Backspace);
    EXPECT_EQ(editor.text(), "\xC3\xA9");
}

TEST(TtyTextEditor, CtrlSSavesAndOtherCtrlKeysDoNotType) {
    TextEditor editor;

    type(editor, "x");
    EXPECT_EQ(press(editor, KeyCode::Char, U's', true), EditResult::Save);
    EXPECT_EQ(editor.text(), "x");
    EXPECT_EQ(press(editor, KeyCode::Char, U'z', true), EditResult::Editing);
    EXPECT_EQ(editor.text(), "x");
}

TEST(TtyTextEditor, EscapeAsksTwiceWhenTheTextChanged) {
    TextEditor editor;

    EXPECT_EQ(press(editor, KeyCode::Escape), EditResult::Cancel); // clean: leaves at once
    type(editor, "x");
    EXPECT_EQ(press(editor, KeyCode::Escape), EditResult::Discard);
    EXPECT_EQ(press(editor, KeyCode::Escape), EditResult::Cancel);
    type(editor, "y");
    EXPECT_EQ(press(editor, KeyCode::Escape), EditResult::Discard);
    (void)press(editor, KeyCode::Left); // another key: the question is forgotten
    EXPECT_EQ(press(editor, KeyCode::Escape), EditResult::Discard);
}

TEST(TtyTextEditor, WipeDropsTheText) {
    TextEditor editor;

    type(editor, "secret page");
    editor.wipe();
    EXPECT_EQ(editor.text(), "");
    EXPECT_FALSE(editor.dirty());
}

TEST(TtyTextEditor, DrawsTheLinesAndTheCaretAndScrolls) {
    TextEditor editor;
    xnote::tty::Grid grid(20, 3);
    const xnote::tty::Painter painter(xnote::tty::Style::Plain, true, false);

    painter.background(grid);
    editor.set("one\ntwo\nthree\nfour\nfive");
    editor.draw(grid, {0, 0, 20, 3}, painter);
    EXPECT_EQ(grid.line(0), "three");
    EXPECT_EQ(grid.line(2), "five"); // the caret line is visible
    EXPECT_NE(grid.at(4, 2).attr.flags & xnote::tty::ATTR_REVERSE, 0);
}
