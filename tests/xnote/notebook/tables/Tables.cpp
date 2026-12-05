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
##  @file Tables.cpp

File Description:
##  Unit tests of the service of the tables: writes, edges, cascades, restore, column changes and the split of older bases
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/tables/Tables.hpp"
#include "xnote/notebook/tables/RowEngine.hpp"
#include "tools/FakeRecords.hpp"
#include "tools/ExpectCode.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <string>
#include <vector>

using xnote::notebook::tables::RowEngine;
using xnote::notebook::tables::RowQuery;
using xnote::notebook::tables::BulkResult;
using xnote::notebook::tables::Tables;
using utils::exception::ExternalCode;

namespace {

const char* TABLE = R"({
  "name": {"en": "Projects", "fr": "Projets"},
  "columns": [
    {"id": "name", "name": "Name", "type": "text"},
    {"id": "status", "name": "Status", "type": "select", "options": ["Idea", "Done"]},
    {"id": "tags", "name": "Tags", "type": "multiselect", "options": ["hardware", "software"]},
    {"id": "due", "name": "Due", "type": "date"},
    {"id": "budget", "name": "Budget", "type": "number"},
    {"id": "spec", "name": "Spec", "type": "relation"},
    {"id": "files", "name": "Files", "type": "file"},
    {"id": "parent", "name": "Parent", "type": "relation", "target": "projects"}
  ],
  "views": [
    {"id": "all", "name": "All", "type": "table", "filters": [{"col": "budget", "op": "gt", "value": "10"}, {"col": "name", "op": "contains", "value": "a"}], "sorts": [{"col": "budget", "dir": "desc"}], "sum": {"budget": "sum"}, "widths": {"budget": 100}},
    {"id": "board", "name": "Board", "type": "kanban", "groupBy": "status", "hidden": ["due"], "order": ["due", "budget"]},
    {"id": "cal", "name": "Cal", "type": "calendar", "dateCol": "due"}
  ]
})";

class TablesTest: public ::testing::Test {
    protected:
        tests::tools::FakeRecords _records;
        Tables _tables{this->_records};
        xnote::storage::Author _me{"Ada example", false};

        xnote::storage::Record table(const std::string& id = "projects", const std::string& json = TABLE)
        {
            return this->_tables.create("tables", json, this->_me, id);
        }

        xnote::storage::Record row(const std::string& cells, const std::string& id = "", const std::string& table = "projects")
        {
            return this->_tables.create("rows", R"({"table":")" + table + R"(","cells":)" + cells + "}", this->_me, id);
        }

        std::string ids(const std::string& table = "projects", const RowQuery& query = RowQuery()) const
        {
            std::string out;

            for (const xnote::storage::Record& record: this->_tables.query(table, query).rows) out += (out.empty() ? "" : " ") + record.id.substr(record.id.find('.') + 1);
            return out;
        }

        std::string cell(const std::string& id, const std::string& column) const
        {
            const std::optional<xnote::storage::Record> record = this->_records.get("rows", id);

            if (!record) return "(no row)";
            const std::string key = "\"" + column + "\":";
            const std::size_t at = record->data.find(key);

            if (at == std::string::npos) return "";
            std::size_t end = at + key.size();
            int depth = 0;

            while (end < record->data.size()) {
                const char c = record->data[end];

                if (c == '[' || c == '{') depth++;
                if (c == ']' || c == '}') {
                    if (depth == 0) break;
                    depth--;
                }
                if (c == ',' && depth == 0) break;
                end++;
            }
            return record->data.substr(at + key.size(), end - at - key.size());
        }

        void page(const std::string& id, const std::string& title)
        {
            (void)this->_records.create("pages", R"({"title":")" + title + R"("})", this->_me, id);
        }
};

}

/* ------------------------------- kinds ------------------------------- */

TEST_F(TablesTest, TheKindsOfTheTables) {
    EXPECT_TRUE(Tables::isKind("tables"));
    EXPECT_TRUE(Tables::isKind("rows"));
    EXPECT_FALSE(Tables::isKind("pages"));
    tests::tools::expectCode([&] {(void)this->_tables.create("pages", "{}", this->_me);}, ExternalCode::NotebookUnknownKind);
}

/* ------------------------------- tables ------------------------------- */

TEST_F(TablesTest, CreateATable) {
    const xnote::storage::Record created = this->table();

    EXPECT_EQ(created.kind, "tables");
    EXPECT_EQ(created.id, "projects");
    EXPECT_EQ(created.rev, 1u);
    EXPECT_NE(created.data.find(R"("options":["Idea","Done"])"), std::string::npos); // normalized
    tests::tools::expectCode([&] {(void)this->table("projects");}, ExternalCode::StorageConflict);
    tests::tools::expectCode([&] {(void)this->table("bad.id");}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([&] {(void)this->table("p", "{}");}, ExternalCode::NotebookInvalid);
    EXPECT_FALSE(this->table("").id.empty()); // the base picks an id
}

TEST_F(TablesTest, UpdateATableKeepsItsColumns) {
    const xnote::storage::Record created = this->table();
    std::string text = TABLE;

    text.replace(text.find(R"("name": {"en": "Projects", "fr": "Projets"})"), std::string(R"("name": {"en": "Projects", "fr": "Projets"})").size(), R"("name": "Work")");
    const xnote::storage::Record updated = this->_tables.update("tables", "projects", text, created.rev, this->_me);

    EXPECT_EQ(updated.rev, 2u);
    EXPECT_NE(updated.data.find("Work"), std::string::npos);
    text.replace(text.find(R"({"id": "budget", "name": "Budget", "type": "number"},)"), std::string(R"({"id": "budget", "name": "Budget", "type": "number"},)").size(), "");
    tests::tools::expectCode([&] {(void)this->_tables.update("tables", "projects", text, updated.rev, this->_me);}, ExternalCode::NotebookTableColumn);
    tests::tools::expectCode([&] {(void)this->_tables.update("tables", "projects", TABLE, 1, this->_me);}, ExternalCode::StorageConflict);
    tests::tools::expectCode([&] {(void)this->_tables.update("tables", "ghost", TABLE, 1, this->_me);}, ExternalCode::StorageNotFound);
}

TEST_F(TablesTest, ANewColumnIsEmptyInEveryRow) {
    const xnote::storage::Record created = this->table();
    std::string text = TABLE;

    (void)this->row(R"({"name":"One"})", "projects.r1");
    text.replace(text.find(R"({"id": "parent")"), 0, R"({"id": "extra", "name": "Extra", "type": "number"}, )");
    EXPECT_NO_THROW((void)this->_tables.update("tables", "projects", text, created.rev, this->_me));
    EXPECT_EQ(this->cell("projects.r1", "extra"), "");
    EXPECT_NO_THROW((void)this->row(R"({"name":"Two","extra":4})", "projects.r2"));
}

/* ------------------------------- rows ------------------------------- */

TEST_F(TablesTest, CreateARowWithAGeneratedId) {
    (void)this->table();
    const xnote::storage::Record a = this->row(R"({"name":" One ","budget":12})");
    const xnote::storage::Record b = this->row(R"({"name":"Two"})");

    EXPECT_EQ(a.id.rfind("projects.", 0), 0u);
    EXPECT_EQ(a.id.size(), std::string("projects.").size() + 26u); // a ULID
    EXPECT_NE(a.id, b.id);
    EXPECT_EQ(a.data, R"({"table":"projects","cells":{"name":"One","budget":12}})");
}

TEST_F(TablesTest, ARowIdIsTheTableThenAPart) {
    (void)this->table();
    EXPECT_EQ(this->row(R"({"name":"One"})", "projects.r1").id, "projects.r1");
    tests::tools::expectCode([&] {(void)this->row(R"({"name":"One"})", "projects.r1");}, ExternalCode::StorageConflict);
    tests::tools::expectCode([&] {(void)this->row(R"({"name":"One"})", "other.r1");}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([&] {(void)this->row(R"({"name":"One"})", "r1");}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([&] {(void)this->row(R"({"name":"One"})", "projects.a b");}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([&] {(void)this->row(R"({"name":"One"})", "projects." + std::string(64, 'x'));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([&] {(void)this->row(R"({"name":"One"})", "projects.");}, ExternalCode::NotebookInvalid);
}

TEST_F(TablesTest, ARowNeedsALiveTable) {
    tests::tools::expectCode([&] {(void)this->row(R"({"name":"One"})");}, ExternalCode::NotebookTableMissing);
    tests::tools::expectCode([&] {(void)this->_tables.create("rows", R"({"cells":{}})", this->_me);}, ExternalCode::NotebookInvalid);
    const xnote::storage::Record created = this->table();

    (void)this->_tables.remove("tables", "projects", created.rev, this->_me);
    tests::tools::expectCode([&] {(void)this->row(R"({"name":"One"})");}, ExternalCode::NotebookTableMissing);
}

TEST_F(TablesTest, CellsAreCheckedOnEveryWrite) {
    (void)this->table();
    tests::tools::expectCode([&] {(void)this->row(R"({"budget":"many"})");}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([&] {(void)this->row(R"({"ghost":1})");}, ExternalCode::NotebookTableColumn);
    const xnote::storage::Record created = this->row(R"({"name":"One"})", "projects.r1");

    tests::tools::expectCode([&] {(void)this->_tables.update("rows", "projects.r1", R"({"table":"projects","cells":{"due":"2026-02-30"}})", created.rev, this->_me);}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([&] {(void)this->_tables.update("rows", "projects.r1", R"({"table":"other","cells":{}})", created.rev, this->_me);}, ExternalCode::NotebookInvalid);
    const xnote::storage::Record updated = this->_tables.update("rows", "projects.r1", R"({"table":"projects","cells":{"name":"One v2","budget":5}})", created.rev, this->_me);

    EXPECT_EQ(updated.rev, 2u);
    EXPECT_EQ(this->cell("projects.r1", "budget"), "5");
    tests::tools::expectCode([&] {(void)this->_tables.update("rows", "projects.r1", R"({"table":"projects","cells":{}})", created.rev, this->_me);}, ExternalCode::StorageConflict);
    tests::tools::expectCode([&] {(void)this->_tables.update("rows", "projects.ghost", R"({"table":"projects","cells":{}})", 1, this->_me);}, ExternalCode::StorageNotFound);
}

TEST_F(TablesTest, ADeletedRowIsGone) {
    (void)this->table();
    const xnote::storage::Record created = this->row(R"({"name":"One"})", "projects.r1");
    const xnote::storage::Record removed = this->_tables.remove("rows", "projects.r1", created.rev, this->_me);

    EXPECT_TRUE(removed.deleted);
    EXPECT_EQ(this->ids(), "");
    tests::tools::expectCode([&] {(void)this->_tables.update("rows", "projects.r1", R"({"table":"projects","cells":{}})", removed.rev, this->_me);}, ExternalCode::StorageNotFound);
}

TEST_F(TablesTest, RowsOfTwoTablesStayApart) {
    (void)this->table("projects");
    (void)this->table("books");
    (void)this->row(R"({"name":"P1"})", "projects.r1");
    (void)this->row(R"({"name":"B1"})", "books.r1", "books");
    (void)this->row(R"({"name":"P2"})", "projects.r2");
    EXPECT_EQ(this->ids("projects"), "r1 r2");
    EXPECT_EQ(this->ids("books"), "r1");
}

/* ------------------------------- edges ------------------------------- */

TEST_F(TablesTest, RelationAndFileCellsMakeEdges) {
    (void)this->table();
    const xnote::storage::Record created = this->row(R"({"name":"One","spec":["home","about"],"files":["m1"]})", "projects.r1");

    EXPECT_EQ(this->_records.getBacklinks({"pages", "home"}).size(), 1u);
    EXPECT_EQ(this->_records.getBacklinks({"pages", "home"})[0].kind, "relation");
    EXPECT_EQ(this->_records.getBacklinks({"pages", "home"})[0].from.kind, "rows");
    EXPECT_EQ(this->_records.getBacklinks({"pages", "about"}).size(), 1u);
    ASSERT_EQ(this->_records.getBacklinks({"media", "m1"}).size(), 1u);
    EXPECT_EQ(this->_records.getBacklinks({"media", "m1"})[0].kind, "file");
    // a relation to the rows of a table
    (void)this->row(R"({"name":"Two","parent":["projects.r1"]})", "projects.r2");
    ASSERT_EQ(this->_records.getBacklinks({"rows", "projects.r1"}).size(), 1u);
    EXPECT_EQ(this->_records.getBacklinks({"rows", "projects.r1"})[0].from.id, "projects.r2");
    // an update replaces them
    const xnote::storage::Record updated = this->_tables.update("rows", "projects.r1", R"({"table":"projects","cells":{"name":"One","spec":["about"]}})", created.rev, this->_me);

    EXPECT_EQ(this->_records.getBacklinks({"pages", "home"}).size(), 0u);
    EXPECT_EQ(this->_records.getBacklinks({"pages", "about"}).size(), 1u);
    EXPECT_EQ(this->_records.getBacklinks({"media", "m1"}).size(), 0u);
    (void)this->_tables.remove("rows", "projects.r1", updated.rev, this->_me);
    EXPECT_EQ(this->_records.getBacklinks({"pages", "about"}).size(), 0u);
}

TEST_F(TablesTest, ATextCellIsNotALink) {
    (void)this->table();
    (void)this->row(R"({"name":"See [[Home]]"})", "projects.r1");
    EXPECT_EQ(this->_records.edgeCount(), 0u);
}

/* ------------------------------- query ------------------------------- */

TEST_F(TablesTest, QueryReadsTheLabelsOfThePages) {
    (void)this->table();
    this->page("home", "Harbour Home");
    this->page("about", "About us");
    (void)this->row(R"({"name":"One","spec":["home"]})", "projects.r1");
    (void)this->row(R"({"name":"Two","spec":["about"]})", "projects.r2");
    (void)this->row(R"({"name":"Three","spec":["gone"]})", "projects.r3"); // a page that does not exist: its id
    RowQuery query;

    query.q = "harbour";
    EXPECT_EQ(this->ids("projects", query), "r1");
    query.q = "gone";
    EXPECT_EQ(this->ids("projects", query), "r3");
    query.q = "";
    query.sorts = std::vector<xnote::notebook::tables::Sort>{RowEngine::parseSort("spec:asc")};
    EXPECT_EQ(this->ids("projects", query), "r2 r3 r1"); // by label: "about us", "gone" (no page: its id), "harbour home"
}

TEST_F(TablesTest, QueryReadsTheTitleOfTheRowsOfARelation) {
    (void)this->table();
    (void)this->row(R"({"name":"Hull"})", "projects.r1");
    (void)this->row(R"({"name":"Mast","parent":["projects.r1"]})", "projects.r2");
    RowQuery query;

    query.q = "hull";
    EXPECT_EQ(this->ids("projects", query), "r1 r2"); // r2 shows "Hull" in its Parent cell
}

TEST_F(TablesTest, QueryAnUnknownTable) {
    tests::tools::expectCode([&] {(void)this->ids("ghost");}, ExternalCode::StorageNotFound);
    const xnote::storage::Record created = this->table();

    (void)this->_tables.remove("tables", "projects", created.rev, this->_me);
    tests::tools::expectCode([&] {(void)this->ids("projects");}, ExternalCode::StorageNotFound);
}

TEST_F(TablesTest, QueryReportsTheTableRevision) {
    const xnote::storage::Record created = this->table();

    EXPECT_EQ(this->_tables.query("projects", RowQuery()).tableRev, created.rev);
    std::string text = TABLE;

    text.replace(text.find("Projects"), 8, "Work");
    const xnote::storage::Record updated = this->_tables.update("tables", "projects", text, created.rev, this->_me);

    EXPECT_EQ(this->_tables.query("projects", RowQuery()).tableRev, updated.rev);
}

/* ------------------------------- delete and restore ------------------------------- */

TEST_F(TablesTest, DeletingATableDeletesItsRows) {
    const xnote::storage::Record created = this->table();

    (void)this->table("books");
    (void)this->row(R"({"name":"One","spec":["home"]})", "projects.r1");
    (void)this->row(R"({"name":"Two"})", "projects.r2");
    (void)this->row(R"({"name":"Book"})", "books.r1", "books");
    const xnote::storage::Record removed = this->_tables.remove("tables", "projects", created.rev, this->_me);

    EXPECT_TRUE(removed.deleted);
    EXPECT_TRUE(this->_records.get("rows", "projects.r1")->deleted);
    EXPECT_TRUE(this->_records.get("rows", "projects.r2")->deleted);
    EXPECT_FALSE(this->_records.get("rows", "books.r1")->deleted);
    EXPECT_EQ(this->_records.getBacklinks({"pages", "home"}).size(), 0u);
}

TEST_F(TablesTest, RestoringATableBringsBackItsRows) {
    const xnote::storage::Record created = this->table();

    (void)this->row(R"({"name":"Early","spec":["home"]})", "projects.r1");
    const xnote::storage::Record early = this->row(R"({"name":"Gone before"})", "projects.r2");
    (void)this->row(R"({"name":"Late"})", "projects.r3");
    (void)this->_tables.remove("rows", "projects.r2", early.rev, this->_me); // deleted by hand, before the table
    const xnote::storage::Record removed = this->_tables.remove("tables", "projects", created.rev, this->_me);

    EXPECT_EQ(this->_records.getBacklinks({"pages", "home"}).size(), 0u);
    const xnote::storage::Record back = this->_tables.update("tables", "projects", TABLE, removed.rev, this->_me, xnote::storage::Op::Revert);

    EXPECT_FALSE(back.deleted);
    EXPECT_EQ(this->ids(), "r1 r3");
    EXPECT_TRUE(this->_records.get("rows", "projects.r2")->deleted); // it stays deleted
    EXPECT_EQ(this->_records.getBacklinks({"pages", "home"}).size(), 1u); // the edges are back
}

TEST_F(TablesTest, ADeletedTableIsNotUpdatedWithoutARestore) {
    const xnote::storage::Record created = this->table();
    const xnote::storage::Record removed = this->_tables.remove("tables", "projects", created.rev, this->_me);

    tests::tools::expectCode([&] {(void)this->_tables.update("tables", "projects", TABLE, removed.rev, this->_me);}, ExternalCode::StorageNotFound);
}

/* ------------------------------- column type ------------------------------- */

TEST_F(TablesTest, ARetypeDryRunWritesNothing) {
    const xnote::storage::Record created = this->table();

    (void)this->row(R"({"name":"One","budget":12})", "projects.r1");
    (void)this->row(R"({"name":"Two","status":"Done"})", "projects.r2");
    (void)this->row(R"({"name":"Three","status":"Idea"})", "projects.r3");
    const std::size_t writes = this->_records.writes;
    const BulkResult result = this->_tables.retype("projects", "status", "number", "", "", true, "en", created.rev, this->_me);

    EXPECT_EQ(this->_records.writes, writes);
    EXPECT_EQ(result.rows, 2u); // the rows with a value
    EXPECT_EQ(result.cleared, 2u); // "Done" and "Idea" are not numbers
    EXPECT_EQ(result.converted, 2u);
    ASSERT_EQ(result.samples.size(), 2u);
    EXPECT_NE(result.samples[0].find(R"("from":"Done")"), std::string::npos) << result.samples[0];
    EXPECT_NE(result.samples[0].find(R"("to":null)"), std::string::npos);
    EXPECT_EQ(this->cell("projects.r2", "status"), "\"Done\"");
}

TEST_F(TablesTest, RetypeTextToNumber) {
    const xnote::storage::Record created = this->table();
    // the budget column becomes a text first, then comes back as a number
    (void)this->row(R"({"name":"One","budget":12})", "projects.r1");
    const BulkResult toText = this->_tables.retype("projects", "budget", "text", "", "", false, "en", created.rev, this->_me);

    EXPECT_EQ(toText.rows, 1u);
    EXPECT_EQ(toText.cleared, 0u);
    EXPECT_EQ(this->cell("projects.r1", "budget"), "\"12\"");
    EXPECT_NE(toText.table.data.find(R"("id":"budget","name":"Budget","type":"text")"), std::string::npos) << toText.table.data;
    EXPECT_EQ(toText.table.rev, created.rev + 1);
    (void)this->_tables.update("rows", "projects.r1", R"({"table":"projects","cells":{"name":"One","budget":"12,5 EUR"}})", 2, this->_me);
    const BulkResult back = this->_tables.retype("projects", "budget", "number", "", "", false, "en", toText.table.rev, this->_me);

    EXPECT_EQ(back.cleared, 1u); // "12,5 EUR" is not a number
    EXPECT_EQ(this->cell("projects.r1", "budget"), "");
}

TEST_F(TablesTest, RetypeToAChoiceDerivesItsOptions) {
    const xnote::storage::Record created = this->table();

    (void)this->row(R"({"name":"One","budget":12})", "projects.r1");
    (void)this->row(R"({"name":"Two","budget":15})", "projects.r2");
    (void)this->row(R"({"name":"Three","budget":12})", "projects.r3");
    const BulkResult result = this->_tables.retype("projects", "budget", "select", "", "", false, "en", created.rev, this->_me);

    EXPECT_EQ(result.cleared, 0u);
    EXPECT_NE(result.table.data.find(R"("type":"select","options":["12","15"])"), std::string::npos) << result.table.data;
    EXPECT_EQ(this->cell("projects.r2", "budget"), "\"15\"");
    // views that no longer fit lose their use of the column: a number filter and a number sort stay, the "gt" does not
    EXPECT_EQ(result.table.data.find(R"("op":"gt")"), std::string::npos);
    EXPECT_NE(result.table.data.find(R"("op":"contains")"), std::string::npos);
    EXPECT_EQ(result.table.data.find(R"("sum":{"budget":"sum"})"), std::string::npos); // "sum" fits a number only
}

TEST_F(TablesTest, RetypeGivesTheOptionsAsked) {
    const xnote::storage::Record created = this->table();

    (void)this->row(R"({"name":"One","budget":12})", "projects.r1");
    const BulkResult result = this->_tables.retype("projects", "budget", "select", "", R"(["12","99"])", false, "en", created.rev, this->_me);

    EXPECT_NE(result.table.data.find(R"("options":["12","99"])"), std::string::npos) << result.table.data;
}

TEST_F(TablesTest, RetypeKeepsTheOptionsAndAddsTheNewValues) {
    const xnote::storage::Record created = this->table();

    (void)this->row(R"({"name":"One","status":"Done"})", "projects.r1");
    (void)this->row(R"({"name":"Two","status":"Odd"})", "projects.r2"); // outside the options
    const BulkResult result = this->_tables.retype("projects", "status", "multiselect", "", "", false, "en", created.rev, this->_me);

    EXPECT_NE(result.table.data.find(R"("type":"multiselect","options":["Idea","Done","Odd"])"), std::string::npos) << result.table.data;
    EXPECT_EQ(this->cell("projects.r1", "status"), R"(["Done"])");
    EXPECT_NE(result.table.data.find(R"("groupBy":"status")"), std::string::npos); // a multiselect can still group
}

TEST_F(TablesTest, RetypeToARelationResolvesTitles) {
    const xnote::storage::Record created = this->table();

    this->page("home", "Harbour Home");
    this->page("about", "About us");
    (void)this->row(R"({"name":"One","status":"harbour home"})", "projects.r1");
    (void)this->row(R"({"name":"Two","status":"Nowhere"})", "projects.r2");
    const BulkResult result = this->_tables.retype("projects", "status", "relation", "", "", false, "en", created.rev, this->_me);

    EXPECT_EQ(this->cell("projects.r1", "status"), R"(["home"])");
    EXPECT_EQ(this->cell("projects.r2", "status"), "");
    EXPECT_EQ(result.cleared, 1u);
    EXPECT_EQ(this->_records.getBacklinks({"pages", "home"}).size(), 1u); // the edge follows
}

TEST_F(TablesTest, RetypeARelationToTextUsesLabels) {
    const xnote::storage::Record created = this->table();

    this->page("home", "Harbour Home");
    (void)this->row(R"({"name":"One","spec":["home","gone"]})", "projects.r1");
    const BulkResult result = this->_tables.retype("projects", "spec", "text", "", "", false, "en", created.rev, this->_me);

    EXPECT_NE(this->_records.get("rows", "projects.r1")->data.find("Harbour Home, gone"), std::string::npos);
    EXPECT_EQ(result.cleared, 0u);
    EXPECT_EQ(this->_records.getBacklinks({"pages", "home"}).size(), 0u); // no longer a relation
}

TEST_F(TablesTest, RetypeRefusals) {
    const xnote::storage::Record created = this->table();

    tests::tools::expectCode([&] {(void)this->_tables.retype("projects", "name", "number", "", "", false, "en", created.rev, this->_me);}, ExternalCode::NotebookTableColumn);
    tests::tools::expectCode([&] {(void)this->_tables.retype("projects", "budget", "money", "", "", false, "en", created.rev, this->_me);}, ExternalCode::NotebookTableColumn);
    tests::tools::expectCode([&] {(void)this->_tables.retype("projects", "ghost", "text", "", "", false, "en", created.rev, this->_me);}, ExternalCode::StorageNotFound);
    tests::tools::expectCode([&] {(void)this->_tables.retype("ghost", "budget", "text", "", "", false, "en", 1, this->_me);}, ExternalCode::StorageNotFound);
    tests::tools::expectCode([&] {(void)this->_tables.retype("projects", "budget", "text", "", "", false, "en", created.rev + 5, this->_me);}, ExternalCode::StorageConflict);
    tests::tools::expectCode([&] {(void)this->_tables.retype("projects", "spec", "relation", "nothing", "", false, "en", created.rev, this->_me);}, ExternalCode::NotebookTableColumn); // no such target table
    tests::tools::expectCode([&] {(void)this->_tables.retype("projects", "status", "select", "", "not json", false, "en", created.rev, this->_me);}, ExternalCode::NotebookTableColumn);
}

TEST_F(TablesTest, RetypeToTheSameTypeChangesNothing) {
    const xnote::storage::Record created = this->table();

    (void)this->row(R"({"name":"One","budget":12})", "projects.r1");
    const std::size_t writes = this->_records.writes;
    const BulkResult result = this->_tables.retype("projects", "budget", "number", "", "", false, "en", created.rev, this->_me);

    EXPECT_EQ(result.rows, 0u);
    EXPECT_EQ(this->_records.writes, writes);
}

TEST_F(TablesTest, AStaleRetypeWritesNothing) {
    const xnote::storage::Record created = this->table();

    (void)this->row(R"({"name":"One","budget":12})", "projects.r1");
    const std::size_t writes = this->_records.writes;

    tests::tools::expectCode([&] {(void)this->_tables.retype("projects", "budget", "text", "", "", false, "en", created.rev + 3, this->_me);}, ExternalCode::StorageConflict);
    EXPECT_EQ(this->_records.writes, writes);
    EXPECT_EQ(this->cell("projects.r1", "budget"), "12");
}

/* ------------------------------- remove a column ------------------------------- */

TEST_F(TablesTest, RemoveAColumn) {
    const xnote::storage::Record created = this->table();

    (void)this->row(R"({"name":"One","budget":12,"due":"2026-12-04","spec":["home"]})", "projects.r1");
    (void)this->row(R"({"name":"Two"})", "projects.r2");
    const BulkResult result = this->_tables.removeColumn("projects", "budget", created.rev, this->_me);

    EXPECT_EQ(result.rows, 1u);
    EXPECT_EQ(this->cell("projects.r1", "budget"), "");
    EXPECT_EQ(this->cell("projects.r1", "due"), "\"2026-12-04\"");
    EXPECT_EQ(result.table.data.find("budget"), std::string::npos) << result.table.data; // the column, the filter, the sort, the sum, the width, the order
    EXPECT_NE(result.table.data.find(R"({"col":"name","op":"contains")"), std::string::npos);
    EXPECT_NE(result.table.data.find(R"("order":["due"])"), std::string::npos) << result.table.data;
    tests::tools::expectCode([&] {(void)this->_tables.removeColumn("projects", "budget", result.table.rev, this->_me);}, ExternalCode::StorageNotFound);
    tests::tools::expectCode([&] {(void)this->_tables.removeColumn("projects", "name", result.table.rev, this->_me);}, ExternalCode::NotebookTableColumn);
    tests::tools::expectCode([&] {(void)this->_tables.removeColumn("projects", "due", created.rev, this->_me);}, ExternalCode::StorageConflict);
}

TEST_F(TablesTest, RemovingARelationColumnRemovesItsEdges) {
    const xnote::storage::Record created = this->table();

    (void)this->row(R"({"name":"One","spec":["home"],"files":["m1"]})", "projects.r1");
    const BulkResult result = this->_tables.removeColumn("projects", "spec", created.rev, this->_me);

    EXPECT_EQ(this->_records.getBacklinks({"pages", "home"}).size(), 0u);
    EXPECT_EQ(this->_records.getBacklinks({"media", "m1"}).size(), 1u); // the file column is not touched
    EXPECT_EQ(result.rows, 1u);
}

TEST_F(TablesTest, RemovingTheColumnOfAViewDropsItsUse) {
    const xnote::storage::Record created = this->table();
    const BulkResult result = this->_tables.removeColumn("projects", "status", created.rev, this->_me); // the kanban group

    EXPECT_EQ(result.table.data.find("groupBy"), std::string::npos) << result.table.data;
    const BulkResult dates = this->_tables.removeColumn("projects", "due", result.table.rev, this->_me); // hidden, order, dateCol

    EXPECT_EQ(dates.table.data.find("dateCol"), std::string::npos) << dates.table.data;
    EXPECT_EQ(dates.table.data.find(R"("hidden":["due"])"), std::string::npos);
}

/* ------------------------------- rename an option ------------------------------- */

TEST_F(TablesTest, RenameAnOption) {
    const xnote::storage::Record created = this->table();

    (void)this->row(R"({"name":"One","status":"Idea","tags":["hardware","software"]})", "projects.r1");
    (void)this->row(R"({"name":"Two","status":"Done"})", "projects.r2");
    const BulkResult result = this->_tables.renameOption("projects", "status", "Idea", "Backlog", created.rev, this->_me);

    EXPECT_EQ(result.rows, 1u);
    EXPECT_EQ(this->cell("projects.r1", "status"), "\"Backlog\"");
    EXPECT_EQ(this->cell("projects.r2", "status"), "\"Done\"");
    EXPECT_NE(result.table.data.find(R"("options":["Backlog","Done"])"), std::string::npos) << result.table.data;
    const BulkResult tags = this->_tables.renameOption("projects", "tags", "software", "hardware", result.table.rev, this->_me); // merge into an existing option

    EXPECT_EQ(this->cell("projects.r1", "tags"), R"(["hardware"])");
    EXPECT_NE(tags.table.data.find(R"("options":["hardware"])"), std::string::npos) << tags.table.data;
}

TEST_F(TablesTest, RenameAnOptionOfAFilter) {
    const xnote::storage::Record created = this->table("projects", R"({"name":"P","columns":[{"id":"name","name":"N","type":"text"},{"id":"status","name":"S","type":"select","options":["Idea","Done"]}],"views":[{"id":"v","name":"V","type":"table","filters":[{"col":"status","op":"is","value":"Idea"}]}]})");
    const BulkResult result = this->_tables.renameOption("projects", "status", "Idea", "Backlog", created.rev, this->_me);

    EXPECT_NE(result.table.data.find(R"("value":"Backlog")"), std::string::npos) << result.table.data;
}

TEST_F(TablesTest, RenameAnOptionRefusals) {
    const xnote::storage::Record created = this->table();

    tests::tools::expectCode([&] {(void)this->_tables.renameOption("projects", "budget", "a", "b", created.rev, this->_me);}, ExternalCode::NotebookTableColumn); // no options
    tests::tools::expectCode([&] {(void)this->_tables.renameOption("projects", "ghost", "a", "b", created.rev, this->_me);}, ExternalCode::StorageNotFound);
    tests::tools::expectCode([&] {(void)this->_tables.renameOption("projects", "status", "Idea", "", created.rev, this->_me);}, ExternalCode::NotebookTableColumn);
    tests::tools::expectCode([&] {(void)this->_tables.renameOption("projects", "status", "Idea", "x", created.rev + 1, this->_me);}, ExternalCode::StorageConflict);
    EXPECT_EQ(this->_tables.renameOption("projects", "status", "Nothing", "Other", created.rev, this->_me).rows, 0u);
}

/* ------------------------------- split ------------------------------- */

TEST_F(TablesTest, SplitMovesTheInlineRows) {
    (void)this->_records.create("tables", R"({"name":{"en":"Old","fr":"Ancien"},"columns":[{"id":"name","name":"Name","type":"text"},{"id":"qty","name":"Qty","type":"number"},{"id":"state","name":"State","type":"select","options":["a","b"]}],"views":[{"id":"all","name":"All","type":"table","filters":[],"sorts":[]}],"rows":[{"id":"r1","cells":{"name":"One","qty":4,"state":"a"}},{"id":"r2","cells":{"name":"Two","qty":"oops","ghost":1,"state":""}},{"id":"has space","cells":{"name":"Three"}}]})", this->_me, "old");
    const std::size_t moved = this->_tables.split();

    EXPECT_EQ(moved, 3u);
    EXPECT_EQ(this->ids("old").size() > 0, true);
    EXPECT_EQ(this->cell("old.r1", "qty"), "4");
    EXPECT_EQ(this->cell("old.r2", "qty"), ""); // refused value dropped
    EXPECT_EQ(this->cell("old.r2", "ghost"), ""); // unknown column dropped
    EXPECT_EQ(this->_tables.query("old", RowQuery()).total, 3u);
    const std::optional<xnote::storage::Record> table = this->_records.get("tables", "old");

    ASSERT_TRUE(table.has_value());
    EXPECT_EQ(table->data.find("\"rows\""), std::string::npos) << table->data;
    EXPECT_EQ(table->rev, 2u);
    EXPECT_EQ(this->_tables.split(), 0u); // idempotent
    EXPECT_EQ(this->_tables.query("old", RowQuery()).total, 3u);
}

TEST_F(TablesTest, SplitLeavesCurrentTablesAlone) {
    (void)this->table();
    (void)this->row(R"({"name":"One"})", "projects.r1");
    const std::size_t writes = this->_records.writes;

    EXPECT_EQ(this->_tables.split(), 0u);
    EXPECT_EQ(this->_records.writes, writes);
}

TEST_F(TablesTest, SplitWithoutAnyTable) {
    EXPECT_EQ(this->_tables.split(), 0u);
}

TEST_F(TablesTest, SplitKeepsEdges) {
    (void)this->_records.create("tables", R"({"name":"Old","columns":[{"id":"name","name":"Name","type":"text"},{"id":"link","name":"Link","type":"relation"}],"views":[{"id":"all","name":"All","type":"table"}],"rows":[{"id":"r1","cells":{"name":"One","link":["home"]}}]})", this->_me, "old");
    EXPECT_EQ(this->_tables.split(), 1u);
    EXPECT_EQ(this->_records.getBacklinks({"pages", "home"}).size(), 1u);
}

/* ------------------------------- title ------------------------------- */

TEST_F(TablesTest, TheTitleOfARow) {
    const xnote::storage::Record created = this->table();
    const xnote::storage::Record one = this->row(R"({"name":"Hull"})", "projects.r1");

    EXPECT_EQ(Tables::title(one.data, created.data), "Hull");
    EXPECT_EQ(Tables::title("{}", created.data), "");
    EXPECT_EQ(Tables::title("not json", created.data), "");
}
