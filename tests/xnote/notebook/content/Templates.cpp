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
##  @file Templates.cpp

File Description:
##  Unit tests of the Templates, the Starter, the ContentSettings and the edges of the new kinds
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/content/ContentSettings.hpp"
#include "xnote/notebook/content/Templates.hpp"
#include "xnote/notebook/demo/Starter.hpp"
#include "xnote/notebook/content/Page.hpp"
#include "xnote/notebook/Notebook.hpp"
#include "tools/FakeRecords.hpp"
#include "tools/ExpectCode.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <string>
#include <vector>

using Code = utils::exception::ExternalCode;
using xnote::notebook::Templates;
using xnote::notebook::ContentSettings;

namespace {

const xnote::storage::Author me;

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

class TemplatesTest: public ::testing::Test {
    protected:
        tests::tools::FakeRecords _records;
        xnote::notebook::Notebook _notebook{this->_records};

        xnote::notebook::UseRequest request(const std::string& title)
        {
            xnote::notebook::UseRequest out;

            out.title = title;
            out.date = "2026-12-04";
            out.time = "09:30";
            out.today = "2026-12-04";
            out.author.name = "Ines";
            return out;
        }
};

} // namespace

/* ------------------------------- variables ------------------------------- */

TEST(TemplatesRender, Variables) {
    EXPECT_EQ(Templates::render("# {{title}} - {{date}} {{ time }} {{week}} by {{author}}", "Plan", "2026-12-04", "09:30", "Ines"), "# Plan - 2026-12-04 09:30 2026-W49 by Ines");
    EXPECT_EQ(Templates::render("{{unknown}} and {{title", "T", "2026-12-04", "09:30", "A"), "{{unknown}} and {{title");
    EXPECT_EQ(Templates::render("", "T", "2026-12-04", "09:30", "A"), "");
}

/* ------------------------------- use ------------------------------- */

TEST_F(TemplatesTest, BlankExistsWithoutRecord) {
    const xnote::notebook::Used used = Templates::use(this->_records, "blank", this->request("Hello"));

    EXPECT_TRUE(used.created);
    EXPECT_EQ(used.record.id, "hello");
    EXPECT_EQ(xnote::notebook::Page::string(used.record.data, "body"), "# Hello\n\n");
    EXPECT_EQ(xnote::notebook::Page::string(used.record.data, "template"), "blank");
    EXPECT_EQ(xnote::notebook::Page::string(used.record.data, "folder"), "Inbox");
}

TEST_F(TemplatesTest, PageIdIsFreedAndGiven) {
    xnote::notebook::Starter::seed(this->_notebook);
    (void)Templates::use(this->_records, "meeting", this->request("Kickoff"));

    EXPECT_EQ(Templates::use(this->_records, "meeting", this->request("Kickoff")).record.id, "kickoff-2");
    EXPECT_EQ(Templates::use(this->_records, "meeting", this->request("Kickoff")).record.id, "kickoff-3");
    xnote::notebook::UseRequest named = this->request("Other");
    named.id = "mine";
    EXPECT_EQ(Templates::use(this->_records, "meeting", named).record.id, "mine");
    tests::tools::expectCode([&] {(void)Templates::use(this->_records, "meeting", named);}, Code::StorageConflict);
}

TEST_F(TemplatesTest, Refusals) {
    tests::tools::expectCode([&] {(void)Templates::use(this->_records, "nothing", this->request("x"));}, Code::StorageNotFound);
    tests::tools::expectCode([&] {(void)Templates::use(this->_records, "blank", this->request(" "));}, Code::NotebookInvalid);
    xnote::notebook::UseRequest into = this->request("x");
    into.into = "journal";
    tests::tools::expectCode([&] {(void)Templates::use(this->_records, "blank", into);}, Code::NotebookInvalid);
    xnote::notebook::UseRequest bad = this->request("x");
    bad.date = "2026-02-30";
    tests::tools::expectCode([&] {(void)Templates::use(this->_records, "blank", bad);}, Code::NotebookInvalid);
}

TEST_F(TemplatesTest, DryRunWritesNothing) {
    xnote::notebook::UseRequest dry = this->request("Plan");
    dry.dryRun = true;
    const xnote::notebook::Used used = Templates::use(this->_records, "blank", dry);

    EXPECT_TRUE(used.dry);
    EXPECT_TRUE(has(used.data, "# Plan")) << used.data;
    EXPECT_EQ(this->_records.writes, 0u);
}

TEST_F(TemplatesTest, JournalCreateThenAppend) {
    xnote::notebook::Starter::seed(this->_notebook);
    xnote::notebook::UseRequest day = this->request("");
    day.into = "journal";
    const xnote::notebook::Used first = Templates::use(this->_records, "daily", day);

    EXPECT_EQ(first.record.id, "2026-12-04");
    EXPECT_TRUE(has(first.record.data, "## 2026-12-04 (2026-W49)")) << first.record.data;
    tests::tools::expectCode([&] {(void)Templates::use(this->_records, "daily", day);}, Code::StorageConflict);
    day.append = true;
    day.rev = first.record.rev;
    day.data = R"({"tags":["plan"]})";
    const xnote::notebook::Used second = Templates::use(this->_records, "daily", day);

    EXPECT_FALSE(second.created);
    EXPECT_EQ(second.record.rev, 2u);
    EXPECT_TRUE(has(second.record.data, "Evening: \\n\\n## 2026-12-04")) << second.record.data;
    EXPECT_TRUE(has(second.record.data, R"("tags":["plan"])")) << second.record.data;
}

TEST_F(TemplatesTest, LanguageOfTheBody) {
    xnote::notebook::Starter::seed(this->_notebook);
    xnote::notebook::UseRequest day = this->request("");
    day.into = "journal";
    day.lang = "fr";

    EXPECT_TRUE(has(Templates::use(this->_records, "daily", day).record.data, "Soir : ")); // the French body of the template
}

/* ------------------------------- starter ------------------------------- */

TEST_F(TemplatesTest, StarterSeedsOnce) {
    xnote::notebook::Starter::seed(this->_notebook);
    const std::size_t written = this->_records.writes;

    EXPECT_GE(written, 6u);
    EXPECT_TRUE(this->_records.get("templates", "blank").has_value());
    EXPECT_TRUE(this->_records.get("templates", "weekly").has_value());
    xnote::notebook::Starter::seed(this->_notebook);
    EXPECT_EQ(this->_records.writes, written); // a second call writes nothing
}

/* ------------------------------- content settings ------------------------------- */

TEST(ContentSettingsTest, DefaultsAndMerge) {
    const std::string defaults = ContentSettings::view("", "[]");

    EXPECT_TRUE(has(defaults, R"("langs":["en","fr"])")) << defaults;
    EXPECT_TRUE(has(defaults, R"("name":"Anonymous")")) << defaults;
    EXPECT_TRUE(has(defaults, R"("known":[])")) << defaults;
    const std::string first = ContentSettings::merge("", R"({"content":{"langs":["fr","en","de"],"defaultLang":"fr"},"author":{"name":"  Ines  "}})");

    EXPECT_TRUE(has(first, R"("langs":["fr","en","de"])")) << first;
    EXPECT_TRUE(has(first, R"("name":"Ines")")) << first;
    EXPECT_EQ(ContentSettings::authorLang(first), "fr");
    const std::string second = ContentSettings::merge(first, R"({"content":{"fallback":"any","untranslatedTags":false}})");

    EXPECT_TRUE(has(second, R"("fallback":"any")")) << second;
    EXPECT_TRUE(has(second, R"("name":"Ines")")) << second; // a missing member keeps its value
    EXPECT_EQ(ContentSettings::authorLang(""), "en");
}

TEST(ContentSettingsTest, Refusals) {
    for (const char* patch: {R"([])", R"({"content":{"langs":[]}})", R"({"content":{"langs":["EN"]}})", R"({"content":{"defaultLang":"de"}})", R"({"content":{"fallback":"x"}})",
                             R"({"content":{"untranslatedTags":"no"}})", R"({"author":{"lang":"zz"}})", R"({"content":5})", R"({"author":{"name":3}})"})
        tests::tools::expectCode([patch] {(void)ContentSettings::merge("", patch);}, Code::NotebookInvalid);
    tests::tools::expectCode([] {(void)ContentSettings::merge("", R"({"content":{"langs":["aa","bb","cc","dd","ee","ff","gg","hh","ii","jj","kk","ll","mm","nn","oo","pp","qq"]}})");}, Code::NotebookInvalid);
}

TEST_F(TemplatesTest, KnownNames) {
    (void)this->_notebook.create("pages", R"({"title":"A","authors":["Tomas","Ines"]})", me);
    (void)this->_notebook.create("pages", R"({"title":"B","authors":["Ines","Wanjiru"]})", me);

    EXPECT_EQ(ContentSettings::knownNames(this->_records, ""), R"(["Anonymous","Ines","Tomas","Wanjiru"])");
}

/* ------------------------------- the settings language follows the records ------------------------------- */

TEST_F(TemplatesTest, MissingLangFollowsTheSettings) {
    EXPECT_EQ(xnote::notebook::Page::lang(this->_notebook.create("tasks", R"({"title":"x"})", me).data), "en");
    (void)this->_records.create("settings", ContentSettings::merge("", R"({"content":{"langs":["fr","en"],"defaultLang":"fr"}})"), me, "content");
    EXPECT_EQ(xnote::notebook::Page::lang(this->_notebook.create("tasks", R"({"title":"y"})", me).data), "fr");
    EXPECT_EQ(xnote::notebook::Page::lang(this->_notebook.create("pages", R"({"title":"P"})", me).data), "fr");
    EXPECT_EQ(xnote::notebook::Page::lang(this->_notebook.create("tasks", R"({"title":"z","lang":"de"})", me).data), "de");
}

/* ------------------------------- journal id, edges, backlinks ------------------------------- */

TEST_F(TemplatesTest, JournalIdIsItsDate) {
    EXPECT_EQ(this->_notebook.create("journal", R"({"date":"2026-12-04"})", me).id, "2026-12-04");
    tests::tools::expectCode([&] {(void)this->_notebook.create("journal", R"({"date":"2026-12-05"})", me, "other");}, Code::NotebookInvalid);
    tests::tools::expectCode([&] {(void)this->_notebook.update("journal", "2026-12-04", R"({"date":"2026-12-05"})", 1, me);}, Code::NotebookInvalid);
}

TEST_F(TemplatesTest, EveryKindLinksToPages) {
    (void)this->_notebook.create("pages", R"({"title":"Garden plan","template":"blank"})", me, "garden");
    (void)this->_notebook.create("tasks", R"({"title":"Seeds","page":"Garden plan"})", me, "t1");
    (void)this->_notebook.create("calendar", R"({"title":"Visit","date":"2026-12-04","note":"see [[Garden plan]]"})", me, "e1");
    (void)this->_notebook.create("bookmarks", R"({"url":"https://garden.example/a","notes":"[[garden plan]]"})", me, "b1");
    (void)this->_notebook.create("snippets", R"({"title":"Water","desc":"[[Garden plan#Water]]"})", me, "s1");
    (void)this->_notebook.create("journal", R"({"date":"2026-12-04","body":"[[Garden plan]]","tasks":["t1"],"events":["e1"]})", me);
    (void)this->_notebook.create("tasks", R"({"title":"Other"})", me, "t2");

    std::vector<std::string> back;
    for (const xnote::notebook::Backlink& link: this->_notebook.backlinks("pages", "garden")) back.push_back(link.kind + ":" + link.id + ":" + link.edge);

    EXPECT_EQ(back, (std::vector<std::string>{"journal:2026-12-04:link", "tasks:t1:link", "calendar:e1:link", "bookmarks:b1:link", "snippets:s1:link"}));
    const std::vector<xnote::notebook::Backlink> mentions = this->_notebook.backlinks("tasks", "t1");

    ASSERT_EQ(mentions.size(), 1u);
    EXPECT_EQ(mentions[0].edge, "mention");
    EXPECT_EQ(mentions[0].date, "2026-12-04");
    ASSERT_EQ(this->_notebook.backlinks("calendar", "e1").size(), 1u);
    ASSERT_EQ(this->_notebook.backlinks("templates", "blank").size(), 1u); // the page made from it
    EXPECT_EQ(this->_notebook.backlinks("templates", "blank")[0].edge, "template");
}

TEST_F(TemplatesTest, EdgesFollowTheEditAndTheDelete) {
    (void)this->_notebook.create("pages", R"({"title":"A"})", me, "a");
    const xnote::storage::Record task = this->_notebook.create("tasks", R"({"title":"x","note":"[[A]]"})", me, "t");

    ASSERT_EQ(this->_notebook.backlinks("pages", "a").size(), 1u);
    const xnote::storage::Record edited = this->_notebook.update("tasks", "t", R"({"title":"x","note":"nothing"})", task.rev, me);

    EXPECT_TRUE(this->_notebook.backlinks("pages", "a").empty());
    (void)this->_notebook.update("tasks", "t", R"({"title":"x","note":"[[A]]"})", edited.rev, me);
    ASSERT_EQ(this->_notebook.backlinks("pages", "a").size(), 1u);
    (void)this->_notebook.remove("tasks", "t", 3, me);
    EXPECT_TRUE(this->_notebook.backlinks("pages", "a").empty());
}
