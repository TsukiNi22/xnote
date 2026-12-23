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
##  @file Kinds.cpp

File Description:
##  Unit tests of the validators of the journal, tasks, calendar, bookmarks, snippets and templates, and of Days
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/content/Check.hpp"
#include "xnote/notebook/content/Days.hpp"
#include "tools/ExpectCode.hpp"
#include <gtest/gtest.h>
#include <string>

using Code = utils::exception::ExternalCode;
using xnote::notebook::Check;
using xnote::notebook::Days;

namespace {

const xnote::storage::Author me;

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

} // namespace

/* ------------------------------- dates ------------------------------- */

TEST(Days, RealDaysOnly) {
    EXPECT_TRUE(Check::isDate("2026-12-31"));
    EXPECT_TRUE(Check::isDate("2028-02-29"));
    EXPECT_FALSE(Check::isDate("2026-02-29"));
    EXPECT_FALSE(Check::isDate("2026-04-31"));
    EXPECT_FALSE(Check::isDate("2026-13-01"));
    EXPECT_FALSE(Check::isDate("0000-01-01"));
    EXPECT_TRUE(Check::isDate("1900-02-28"));
    EXPECT_FALSE(Check::isDate("1900-02-29"));
}

TEST(Days, AddAcrossMonthsAndYears) {
    EXPECT_EQ(Days::add("2026-12-30", 3), "2027-01-02");
    EXPECT_EQ(Days::add("2027-03-01", -1), "2027-02-28");
    EXPECT_EQ(Days::add("2028-03-01", -1), "2028-02-29");
    EXPECT_EQ(Days::number("1970-01-01"), 0);
    EXPECT_EQ(Days::date(Days::number("2026-12-05")), "2026-12-05");
    EXPECT_EQ(Days::number("2027-01-01") - Days::number("2026-01-01"), 365);
}

TEST(Days, IsoWeek) {
    EXPECT_EQ(Days::week("2026-12-05"), "2026-W49");
    EXPECT_EQ(Days::week("2026-01-01"), "2026-W01");
    EXPECT_EQ(Days::week("2027-01-01"), "2026-W53"); // a Friday: it belongs to the last week of 2026
    EXPECT_EQ(Days::week("2024-12-30"), "2025-W01"); // a Monday of the first week of 2025
}

/* ------------------------------- journal ------------------------------- */

TEST(CheckJournal, Valid) {
    const std::string out = Check::journal(R"({"date":"2026-12-04","body":"Day","mood":4,"tags":["#a","a","b"],"tasks":["t1","t1"],"events":["e1"]})");

    EXPECT_TRUE(has(out, R"("tags":["a","b"])")) << out;
    EXPECT_TRUE(has(out, R"("tasks":["t1"])")) << out;
    EXPECT_TRUE(has(out, R"("lang":"en")")) << out;
}

TEST(CheckJournal, Invalid) {
    tests::tools::expectCode([] {(void)Check::journal(R"({"body":"x"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::journal(R"({"date":"2026-02-30"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::journal(R"({"date":"2026-12-04","mood":6})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::journal(R"({"date":"2026-12-04","tasks":["a b"]})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::journal(R"({"date":"2026-12-04","tasks":"t1"})");}, Code::NotebookInvalid);
}

TEST(CheckJournal, TranslationAndDefaultLanguage) {
    const std::string out = Check::journal(R"({"date":"2026-12-04","body":"Day","tr":{"fr":{"body":"Jour"},"de":{"body":" "}}})", "fr");

    EXPECT_TRUE(has(out, R"("lang":"fr")")) << out;
    EXPECT_FALSE(has(out, "\"tr\"")) << out; // the translation in the source language is dropped: the record is French
    EXPECT_FALSE(has(out, "\"de\"")) << out;
}

/* ------------------------------- tasks ------------------------------- */

TEST(CheckTask, DefaultsAndDone) {
    const std::string open = Check::task(R"({"title":" Buy bread "})");

    EXPECT_TRUE(has(open, R"("title":"Buy bread")")) << open;
    EXPECT_TRUE(has(open, R"("priority":2)")) << open;
    EXPECT_FALSE(has(open, "doneAt")) << open;
    const std::string done = Check::task(R"({"title":"x","done":true})");
    EXPECT_TRUE(has(done, "\"doneAt\":\"")) << done;
    const std::string kept = Check::task(R"({"title":"x","done":true,"doneAt":"2026-11-01"})");
    EXPECT_TRUE(has(kept, R"("doneAt":"2026-11-01")")) << kept;
    const std::string undone = Check::task(R"({"title":"x","done":false,"doneAt":"2026-11-01"})");
    EXPECT_FALSE(has(undone, "doneAt")) << undone;
}

TEST(CheckTask, Fields) {
    const std::string out = Check::task(R"({"title":"x","due":"2027-01-08","priority":1,"page":"Garden plan","note":"see [[Garden plan]]","tags":["garden"]})");

    EXPECT_TRUE(has(out, R"("due":"2027-01-08")")) << out;
    EXPECT_TRUE(has(out, R"("note":"see [[Garden plan]]")")) << out;
    EXPECT_TRUE(has(Check::task(R"({"title":"x","due":null})"), R"("due":null)"));
    EXPECT_FALSE(has(Check::task(R"({"title":"x","due":""})"), "\"due\":\"\""));
}

TEST(CheckTask, Invalid) {
    tests::tools::expectCode([] {(void)Check::task(R"({})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::task(R"({"title":"x","priority":0})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::task(R"({"title":"x","priority":4})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::task(R"({"title":"x","due":"2026-02-30"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::task(R"({"title":"x","done":"yes"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::task(R"({"title":"x","doneAt":"soon"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::task("{\"title\":\"" + std::string(501, 'a') + "\"}");}, Code::NotebookLimit);
}

/* ------------------------------- calendar ------------------------------- */

TEST(CheckCalendar, AllDayAndTimed) {
    const std::string day = Check::calendar(R"({"title":"Holiday","date":"2026-12-24","end":"2026-12-26"})");

    EXPECT_TRUE(has(day, R"("kind":"meeting")")) << day;
    EXPECT_FALSE(has(day, "\"time\"")) << day;
    const std::string timed = Check::calendar(R"({"title":"Call","date":"2026-12-04","time":"09:30","endTime":"10:00","kind":"focus","time2":1})");
    EXPECT_TRUE(has(timed, R"("endTime":"10:00")")) << timed;
    const std::string blank = Check::calendar(R"({"title":"x","date":"2026-12-04","time":"","endTime":"","end":""})");
    EXPECT_FALSE(has(blank, "endTime")) << blank;
    EXPECT_FALSE(has(blank, "\"end\"")) << blank;
}

TEST(CheckCalendar, Invalid) {
    tests::tools::expectCode([] {(void)Check::calendar(R"({"date":"2026-12-04"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::calendar(R"({"title":"x"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::calendar(R"({"title":"x","date":"2026-12-04","end":"2026-12-03"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::calendar(R"({"title":"x","date":"2026-12-04","time":"24:00"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::calendar(R"({"title":"x","date":"2026-12-04","time":"9:30"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::calendar(R"({"title":"x","date":"2026-12-04","endTime":"10:00"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::calendar(R"({"title":"x","date":"2026-12-04","time":"10:00","endTime":"10:00"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::calendar(R"({"title":"x","date":"2026-12-04","kind":"party"})");}, Code::NotebookInvalid);
    // a multi-day event may end earlier in the day than it starts
    EXPECT_NO_THROW((void)Check::calendar(R"({"title":"x","date":"2026-12-04","end":"2026-12-05","time":"22:00","endTime":"06:00"})"));
}

/* ------------------------------- bookmarks ------------------------------- */

TEST(CheckBookmark, SiteSavedAndPreview) {
    const std::string out = Check::bookmark(R"({"url":"https://WWW.Tides.example:8443/harmonics?a=1","preview":{"x":1},"notes":"a [[Tides]] note"})");

    EXPECT_TRUE(has(out, R"("site":"tides.example")")) << out;
    EXPECT_TRUE(has(out, R"("title":"tides.example")")) << out;
    EXPECT_TRUE(has(out, R"("preview":null)")) << out;
    EXPECT_TRUE(has(out, "\"saved\":\"")) << out;
}

TEST(CheckBookmark, Invalid) {
    for (const char* url: {"", "javascript:alert(1)", "data:text/html,x", "file:///etc/passwd", "ftp://host.example/a", "https://", "https:///path", "https://bad host.example/", "tides.example"})
        tests::tools::expectCode([url] {(void)Check::bookmark(std::string(R"({"url":")") + url + "\"}");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::bookmark(R"({"title":"x"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::bookmark("{\"url\":\"https://a.example/" + std::string(2100, 'a') + "\"}");}, Code::NotebookLimit);
}

/* ------------------------------- snippets ------------------------------- */

TEST(CheckSnippet, Syntax) {
    const std::string out = Check::snippet(R"({"title":"Debounce","syntax":"JS","code":"  x\n","desc":"d","tags":["web"]})");

    EXPECT_TRUE(has(out, R"("syntax":"js")")) << out;
    EXPECT_TRUE(has(out, R"("code":"  x\n")")) << out; // code keeps its spaces
    EXPECT_TRUE(has(Check::snippet(R"({"title":"x"})"), R"("syntax":"text")"));
    EXPECT_TRUE(has(Check::snippet(R"({"title":"x","syntax":"c++"})"), R"("syntax":"c++")"));
}

TEST(CheckSnippet, Invalid) {
    tests::tools::expectCode([] {(void)Check::snippet(R"({"syntax":"js"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::snippet(R"({"title":"x","syntax":"a b"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::snippet(R"({"title":"x","code":5})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::snippet("{\"title\":\"x\",\"code\":\"" + std::string((512u << 10) + 1, 'a') + "\"}");}, Code::NotebookLimit);
}

/* ------------------------------- templates ------------------------------- */

TEST(CheckTemplate, TextOrLanguageObjects) {
    const std::string plain = Check::templ(R"({"name":" Daily ","body":"# {{title}}\n\n"})");

    EXPECT_TRUE(has(plain, R"("name":"Daily")")) << plain;
    EXPECT_TRUE(has(plain, R"("body":"# {{title}}\n\n")")) << plain; // the body is not trimmed
    EXPECT_TRUE(has(plain, R"("kinds":["pages"])")) << plain;
    const std::string two = Check::templ(R"({"name":{"en":"Meeting","fr":"Réunion","de":""},"body":{"en":"x"},"kinds":["journal","pages","pages"],"icon":"users"})");
    EXPECT_FALSE(has(two, "\"de\"")) << two;
    EXPECT_TRUE(has(two, R"("kinds":["pages","journal"])")) << two;
}

TEST(CheckTemplate, Invalid) {
    tests::tools::expectCode([] {(void)Check::templ(R"({"body":"x"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::templ(R"({"name":"x"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::templ(R"({"name":"x","body":" "})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::templ(R"({"name":"x","body":"y","kinds":["tasks"]})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::templ(R"({"name":"x","body":"y","icon":"Bad Icon"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::templ(R"({"name":{"EN":"x"},"body":"y"})");}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)Check::templ(R"({"name":5,"body":"y"})");}, Code::NotebookInvalid);
}

TEST(CheckKinds, UnknownKindAndDispatch) {
    tests::tools::expectCode([] {(void)Check::normalize("entities", "{}", xnote::storage::Author{});}, Code::NotebookUnknownKind);
    EXPECT_TRUE(has(Check::normalize("tasks", R"({"title":"x"})", me, "fr"), R"("lang":"fr")"));
}
