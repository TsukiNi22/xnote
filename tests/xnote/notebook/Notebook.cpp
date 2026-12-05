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
##  @file Notebook.cpp

File Description:
##  Unit tests of the Notebook mode service
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/Notebook.hpp"
#include "tools/FakeRecords.hpp"
#include "tools/ExpectCode.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <algorithm>
#include <string>
#include <vector>

using utils::exception::ExternalCode;
using xnote::notebook::Notebook;

namespace {

const xnote::storage::Author me;

std::string page(const std::string& title, const std::string& body = "")
{
    return R"({"title":")" + title + R"(","body":")" + body + R"("})";
}

// ids of the backlinks, "kind:id"
std::vector<std::string> back(const Notebook& notebook, const std::string& id)
{
    std::vector<std::string> out;

    for (const xnote::notebook::Backlink& link: notebook.backlinks(id)) out.push_back(link.kind + ":" + link.id);
    return out;
}

} // namespace

/* ------------------------------- kinds ------------------------------- */

TEST(Notebook, KindsOfTheMode) {
    const std::vector<std::string_view>& kinds = Notebook::kinds();

    EXPECT_EQ(kinds.size(), 10u);
    EXPECT_NE(std::find(kinds.begin(), kinds.end(), "pages"), kinds.end());
    EXPECT_NE(std::find(kinds.begin(), kinds.end(), "journal"), kinds.end());
    EXPECT_NE(std::find(kinds.begin(), kinds.end(), "calendar"), kinds.end()); // calendar events of the web views (/events is the SSE stream)
    EXPECT_EQ(std::find(kinds.begin(), kinds.end(), "events"), kinds.end());
}

TEST(Notebook, KindsAreValidRecordKinds) {
    // Record kinds: 1 to 32 characters among a-z, 0-9 and _ (StorageInvalidKind otherwise)
    for (const std::string_view kind: Notebook::kinds()) {
        EXPECT_FALSE(kind.empty());
        EXPECT_LE(kind.size(), 32u);
        EXPECT_TRUE(std::all_of(kind.begin(), kind.end(), [](const char c) {return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';})) << kind;
    }
}

TEST(Notebook, IsKind) {
    EXPECT_TRUE(Notebook::isKind("tasks"));
    EXPECT_FALSE(Notebook::isKind("entities"));
    EXPECT_FALSE(Notebook::isKind(""));
}

/* ------------------------------- writes ------------------------------- */

TEST(Notebook, CreateChecksTheData) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    tests::tools::expectCode([&] {(void)notebook.create("pages", "{}", me);}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([&] {(void)notebook.create("entities", "{}", me);}, ExternalCode::NotebookUnknownKind);
    EXPECT_EQ(records.writes, 0u); // nothing reached the storage
    const xnote::storage::Record record = notebook.create("pages", R"({"title":"  Home "})", me);
    EXPECT_NE(record.data.find("\"title\":\"Home\""), std::string::npos); // the normalized data is stored
    EXPECT_NE(record.data.find("\"authors\":[\"user\"]"), std::string::npos);
}

TEST(Notebook, CreateKeepsTheClientIdAndKeysAJournalByItsDate) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    EXPECT_EQ(notebook.create("pages", page("Home"), me, "home").id, "home");
    EXPECT_EQ(notebook.create("journal", R"({"date":"2026-12-02"})", me).id, "2026-12-02");
    EXPECT_EQ(notebook.create("pages", page("Other"), me).id.rfind("gen", 0), 0u); // a generated id
    tests::tools::expectCode([&] {(void)notebook.create("journal", R"({"date":"2026-12-02"})", me);}, ExternalCode::StorageConflict); // one entry a day
}

TEST(Notebook, UpdateAndRemoveUnknownRecord) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    tests::tools::expectCode([&] {(void)notebook.update("pages", "nope", page("A"), 1, me);}, ExternalCode::StorageNotFound);
    const xnote::storage::Record record = notebook.create("pages", page("A"), me, "a");
    notebook.remove("pages", "a", record.rev, me);
    tests::tools::expectCode([&] {(void)notebook.update("pages", "a", page("A"), 2, me);}, ExternalCode::StorageNotFound); // deleted
}

TEST(Notebook, UpdateKeepsTheRevisionRule) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);
    const xnote::storage::Record record = notebook.create("pages", page("A"), me, "a");

    tests::tools::expectCode([&] {(void)notebook.update("pages", "a", page("A2"), record.rev + 5, me);}, ExternalCode::StorageConflict);
    EXPECT_EQ(notebook.update("pages", "a", page("A2"), record.rev, me).rev, 2u);
}

/* ------------------------------- links ------------------------------- */

TEST(Notebook, LinkToAnExistingPageIsAnEdgeToItsId) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    notebook.create("pages", page("Home"), me, "home");
    notebook.create("pages", page("Plan", "Back to [[home]] and [[Home#Top|up]]"), me, "plan");
    EXPECT_EQ(notebook.outgoing("pages", "plan"), std::vector<std::string>{"home"}); // title match, doubles gone
    EXPECT_EQ(back(notebook, "home"), std::vector<std::string>{"pages:plan"});
    EXPECT_TRUE(back(notebook, "plan").empty());
}

TEST(Notebook, LinkToAMissingPageWaitsForIt) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    notebook.create("pages", page("Plan", "See [[Garden plan 2027]]"), me, "plan");
    EXPECT_EQ(notebook.outgoing("pages", "plan"), std::vector<std::string>{"garden-plan-2027"}); // the slug of the title
    notebook.create("pages", page("Garden Plan 2027"), me, "garden"); // written later, other case
    EXPECT_EQ(notebook.outgoing("pages", "plan"), std::vector<std::string>{"garden"});
    EXPECT_EQ(back(notebook, "garden"), std::vector<std::string>{"pages:plan"});
}

TEST(Notebook, BacklinksSeeUnresolvedTitlesOfThePage) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    notebook.create("pages", page("Plan", "[[Target]]"), me, "plan");
    notebook.create("pages", page("Target"), me, "t");
    notebook.create("journal", R"({"date":"2026-12-02","body":"met about [[target]]"})", me);
    EXPECT_EQ(back(notebook, "t"), (std::vector<std::string>{"journal:2026-12-02", "pages:plan"})); // sorted by kind then id
    EXPECT_EQ(notebook.backlinks("t")[0].title, "2026-12-02");
    EXPECT_EQ(notebook.backlinks("t")[1].title, "Plan");
}

TEST(Notebook, RenamingAPageMovesTheLinks) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    notebook.create("pages", page("Old name"), me, "p");
    notebook.create("pages", page("Src", "[[Old name]] [[New name]]"), me, "src");
    EXPECT_EQ(notebook.outgoing("pages", "src"), (std::vector<std::string>{"p", "new-name"}));
    notebook.update("pages", "p", page("New name"), 1, me);
    EXPECT_EQ(notebook.outgoing("pages", "src"), (std::vector<std::string>{"old-name", "p"})); // one title is free again, the other taken
    EXPECT_EQ(back(notebook, "p"), std::vector<std::string>{"pages:src"});
}

TEST(Notebook, SelfLinkIsNotAnEdge) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    notebook.create("pages", page("Me", "[[Me]] [[me]]"), me, "me");
    EXPECT_TRUE(notebook.outgoing("pages", "me").empty());
    EXPECT_TRUE(back(notebook, "me").empty());
}

TEST(Notebook, CodeIsNotALink) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    notebook.create("pages", page("A", "`[[B]]`"), me, "a");
    EXPECT_TRUE(notebook.outgoing("pages", "a").empty());
}

TEST(Notebook, TranslationsLinkAndAnswerToo) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    notebook.create("pages", R"({"title":"Home","tr":{"fr":{"title":"Accueil","body":"x"}}})", me, "home");
    notebook.create("pages", page("Src", "[[Accueil]]"), me, "src"); // the title of a translation resolves
    EXPECT_EQ(notebook.outgoing("pages", "src"), std::vector<std::string>{"home"});
    notebook.create("pages", R"({"title":"Other","body":"x","tr":{"fr":{"body":"[[Home]]"}}})", me, "other"); // a link in a translation
    EXPECT_EQ(back(notebook, "home"), (std::vector<std::string>{"pages:other", "pages:src"}));
}

TEST(Notebook, RemovedPageGivesBackItsSources) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    notebook.create("pages", page("Target"), me, "t");
    const xnote::storage::Record source = notebook.create("pages", page("Src", "[[Target]]"), me, "src");
    EXPECT_EQ(notebook.outgoing("pages", "src"), std::vector<std::string>{"t"});
    notebook.remove("pages", "t", 1, me);
    EXPECT_EQ(notebook.outgoing("pages", "src"), std::vector<std::string>{"target"}); // waits for a new page again
    notebook.remove("pages", "src", source.rev, me);
    EXPECT_TRUE(notebook.outgoing("pages", "src").empty()); // a removed source has no edge
    EXPECT_TRUE(back(notebook, "t").empty());
}

TEST(Notebook, DeletedSourceIsNotABacklink) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    notebook.create("pages", page("T"), me, "t");
    notebook.create("pages", page("S", "[[T]]"), me, "s");
    notebook.remove("pages", "s", 1, me);
    EXPECT_TRUE(back(notebook, "t").empty());
}

TEST(Notebook, ReindexRebuildsEveryEdge) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    notebook.create("pages", page("T"), me, "t");
    notebook.create("pages", page("S", "[[T]]"), me, "s");
    records.setEdges({"pages", "s"}, "link", {}); // lost
    EXPECT_TRUE(back(notebook, "t").empty());
    notebook.reindex();
    EXPECT_EQ(back(notebook, "t"), std::vector<std::string>{"pages:s"});
}

TEST(Notebook, KindsWithoutLinksHaveNoEdges) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    notebook.create("templates", R"({"name":"x","body":"[[T]]"})", me, "tpl");
    notebook.create("tasks", R"({"title":"[[T]] in a title is no link"})", me, "tk");
    EXPECT_EQ(records.edgeCount(), 0u);
}

TEST(Notebook, ManyPagesAreIndexedAcrossListPages) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);

    for (int i = 0; i < 620; i++) notebook.create("pages", page("P" + std::to_string(i)), me, "p" + std::to_string(i)); // more than one list page (500)
    notebook.create("pages", page("Src", "[[P0]] [[P619]]"), me, "src");
    EXPECT_EQ(notebook.outgoing("pages", "src"), (std::vector<std::string>{"p0", "p619"}));
}
