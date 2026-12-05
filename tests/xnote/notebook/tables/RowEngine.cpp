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
##  @file RowEngine.cpp

File Description:
##  Unit tests of the query of the rows of a table: filters, sorts, groups, summaries, search, paging
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/tables/RowEngine.hpp"
#include "xnote/notebook/tables/TableCheck.hpp"
#include "tools/ExpectCode.hpp"
#include <gtest/gtest.h>
#include <yyjson.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

using xnote::notebook::tables::Row;
using xnote::notebook::tables::RowAnswer;
using xnote::notebook::tables::RowEngine;
using xnote::notebook::tables::RowQuery;
using xnote::notebook::tables::Table;
using xnote::notebook::tables::TableCheck;
using utils::exception::ExternalCode;

namespace {

const char* TABLE = R"({
  "name": "Projects",
  "columns": [
    {"id": "name", "name": "Name", "type": "text"},
    {"id": "status", "name": "Status", "type": "select", "options": ["Idea", "Planned", "In progress", "Done"]},
    {"id": "tags", "name": "Tags", "type": "multiselect", "options": ["hardware", "software", "data", "admin"]},
    {"id": "due", "name": "Due", "type": "date"},
    {"id": "budget", "name": "Budget", "type": "number"},
    {"id": "done", "name": "Done", "type": "checkbox"},
    {"id": "stars", "name": "Stars", "type": "rating"},
    {"id": "owner", "name": "Owner", "type": "person"},
    {"id": "link", "name": "Link", "type": "url"},
    {"id": "spec", "name": "Spec", "type": "relation"}
  ],
  "views": [
    {"id": "all", "name": "All", "type": "table", "filters": [], "sorts": [{"col": "budget", "dir": "desc"}]},
    {"id": "board", "name": "Board", "type": "kanban", "groupBy": "status", "filters": [{"col": "budget", "op": "gt", "value": "100"}], "sorts": []}
  ]
})";

class RowEngineTest: public ::testing::Test {
    protected:
        Table _table;
        std::vector<Row> _rows;

        void add(const std::string& id, const std::string& cells)
        {
            xnote::storage::Record record;

            record.kind = "rows";
            record.id = "projects." + id;
            record.data = TableCheck::row(this->_table, R"({"table":"projects","cells":)" + cells + "}");
            record.rev = 1;
            record.created = record.updated = static_cast<std::int64_t>(this->_rows.size() + 1);
            this->_rows.push_back(TableCheck::readRow(this->_table, record));
        }

        void SetUp(void) override
        {
            (void)TableCheck::table(TABLE, nullptr, this->_table);
            this->_table.id = "projects";
            this->add("r1", R"({"name":"Hull v2","status":"In progress","tags":["hardware"],"due":"2026-12-20","budget":600,"stars":4,"owner":"Ines"})");
            this->add("r2", R"({"name":"Field logger v10","status":"In progress","tags":["software"],"due":"2026-12-07","budget":150,"stars":5,"owner":"Tomas"})");
            this->add("r3", R"({"name":"Field logger v2","status":"Planned","tags":["admin"],"due":"2026-12-18","budget":90,"stars":3,"owner":"Lucas"})");
            this->add("r4", R"({"name":"Étude radio","status":"Planned","tags":["hardware","data"],"due":"2027-01-05","budget":220,"done":true,"owner":"Wanjiru"})");
            this->add("r5", R"({"name":"Nightly job","status":"Done","tags":["software","data"],"due":"2026-11-15","budget":0,"done":true,"stars":5,"owner":"Tomas"})");
            this->add("r6", R"({"name":"Solar controller","status":"Idea","tags":["hardware"],"budget":310})");
            this->add("r7", R"({"name":"Dashboard"})");
            this->add("r8", R"({"name":"Zebra","status":"Archived","due":"2026-12-07","budget":150,"owner":"Ines"})");
        }

        RowAnswer run(const RowQuery& query = RowQuery()) const
        {
            return RowEngine::run(this->_table, this->_rows, query, nullptr, 7);
        }

        // The ids (without the table) of the rows, in order
        static std::string ids(const RowAnswer& answer)
        {
            std::string out;

            for (const xnote::storage::Record& record: answer.rows) out += (out.empty() ? "" : " ") + record.id.substr(record.id.find('.') + 1);
            return out;
        }

        std::string filtered(const std::string& spec) const
        {
            RowQuery query;

            query.filters = std::vector<xnote::notebook::tables::Filter>{RowEngine::parseFilter(spec)};
            query.today = "2026-12-05";
            return ids(this->run(query));
        }

        std::string sorted(const std::string& spec) const
        {
            RowQuery query;

            query.sorts = std::vector<xnote::notebook::tables::Sort>{};
            for (std::size_t from = 0; from <= spec.size();) {
                const std::size_t at = spec.find(' ', from);

                query.sorts->push_back(RowEngine::parseSort(spec.substr(from, at == std::string::npos ? std::string::npos : at - from)));
                if (at == std::string::npos) break;
                from = at + 1;
            }
            return ids(this->run(query));
        }
};

}

/* ------------------------------- parameters ------------------------------- */

TEST_F(RowEngineTest, ParseTheTextsOfTheQueryString) {
    const xnote::notebook::tables::Filter filter = RowEngine::parseFilter("name:contains:a:b c");

    EXPECT_EQ(filter.col, "name");
    EXPECT_EQ(filter.op, "contains");
    EXPECT_EQ(filter.value, "a:b c"); // the rest after the second colon
    EXPECT_EQ(RowEngine::parseFilter("due:empty").value, "");
    EXPECT_EQ(RowEngine::parseFilter("due:empty:").op, "empty");
    tests::tools::expectCode([] {(void)RowEngine::parseFilter("nocolon");}, ExternalCode::NotebookTableQuery);
    tests::tools::expectCode([] {(void)RowEngine::parseFilter(":eq:1");}, ExternalCode::NotebookTableQuery);
    EXPECT_TRUE(RowEngine::parseSort("name:desc").desc);
    EXPECT_FALSE(RowEngine::parseSort("name:asc").desc);
    EXPECT_FALSE(RowEngine::parseSort("name").desc);
    EXPECT_EQ(RowEngine::parseSort("@created:desc").col, "@created");
    tests::tools::expectCode([] {(void)RowEngine::parseSort("name:up");}, ExternalCode::NotebookTableQuery);
    EXPECT_EQ(RowEngine::parseSum("budget:sum").second, "sum");
    tests::tools::expectCode([] {(void)RowEngine::parseSum("budget");}, ExternalCode::NotebookTableQuery);
}

TEST_F(RowEngineTest, DaysAdd) {
    EXPECT_EQ(RowEngine::addDays("2026-12-05", 3), "2026-12-08");
    EXPECT_EQ(RowEngine::addDays("2026-12-30", 3), "2027-01-02");
    EXPECT_EQ(RowEngine::addDays("2024-02-28", 1), "2024-02-29");
    EXPECT_EQ(RowEngine::addDays("2026-02-28", 1), "2026-03-01");
    EXPECT_EQ(RowEngine::addDays("2026-03-01", -1), "2026-02-28");
    EXPECT_EQ(RowEngine::addDays("2026-01-01", -1), "2025-12-31");
}

/* ------------------------------- no filter ------------------------------- */

TEST_F(RowEngineTest, EveryRowInCreationOrder) {
    const RowAnswer answer = this->run();

    EXPECT_EQ(ids(answer), "r1 r2 r3 r4 r5 r6 r7 r8");
    EXPECT_EQ(answer.total, 8u);
    EXPECT_EQ(answer.tableRows, 8u);
    EXPECT_EQ(answer.tableRev, 7u);
    EXPECT_EQ(answer.next, 0u);
    EXPECT_FALSE(answer.grouped);
}

/* ------------------------------- filters ------------------------------- */

TEST_F(RowEngineTest, TextFilters) {
    EXPECT_EQ(this->filtered("name:contains:etude"), "r4"); // no accent, any case
    EXPECT_EQ(this->filtered("name:contains:FIELD LOGGER"), "r2 r3");
    EXPECT_EQ(this->filtered("name:eq:nightly JOB"), "r5");
    EXPECT_EQ(this->filtered("name:eq:nightly"), "");
    EXPECT_EQ(this->filtered("name:neq:zebra"), "r1 r2 r3 r4 r5 r6 r7");
    EXPECT_EQ(this->filtered("name:notempty"), "r1 r2 r3 r4 r5 r6 r7 r8");
    EXPECT_EQ(this->filtered("name:empty"), "");
    EXPECT_EQ(this->filtered("link:empty"), "r1 r2 r3 r4 r5 r6 r7 r8");
    EXPECT_EQ(this->filtered("link:contains:wiki"), "");
}

TEST_F(RowEngineTest, NumberFilters) {
    EXPECT_EQ(this->filtered("budget:eq:150"), "r2 r8");
    EXPECT_EQ(this->filtered("budget:gt:150"), "r1 r4 r6");
    EXPECT_EQ(this->filtered("budget:gte:150"), "r1 r2 r4 r6 r8");
    EXPECT_EQ(this->filtered("budget:lt:150"), "r3 r5");
    EXPECT_EQ(this->filtered("budget:lte:150"), "r2 r3 r5 r8");
    EXPECT_EQ(this->filtered("budget:neq:150"), "r1 r3 r4 r5 r6 r7"); // an empty value is "not 150"
    EXPECT_EQ(this->filtered("budget:eq:0"), "r5"); // 0 is a value
    EXPECT_EQ(this->filtered("budget:empty"), "r7");
    EXPECT_EQ(this->filtered("budget:notempty"), "r1 r2 r3 r4 r5 r6 r8");
    EXPECT_EQ(this->filtered("budget:lt:1000"), "r1 r2 r3 r4 r5 r6 r8"); // the empty one never matches an order
    EXPECT_EQ(this->filtered("budget:gt:-5"), "r1 r2 r3 r4 r5 r6 r8");
}

TEST_F(RowEngineTest, ChoiceFilters) {
    EXPECT_EQ(this->filtered("status:is:Planned"), "r3 r4");
    EXPECT_EQ(this->filtered("status:is:planned"), ""); // exact
    EXPECT_EQ(this->filtered("status:neq:Planned"), "r1 r2 r5 r6 r7 r8");
    EXPECT_EQ(this->filtered("status:is:Archived"), "r8"); // a value outside the options
    EXPECT_EQ(this->filtered("status:empty"), "r7");
    EXPECT_EQ(this->filtered("status:notempty"), "r1 r2 r3 r4 r5 r6 r8");
    EXPECT_EQ(this->filtered("owner:is:Tomas"), "r2 r5");
    EXPECT_EQ(this->filtered("tags:has:hardware"), "r1 r4 r6");
    EXPECT_EQ(this->filtered("tags:hasnot:hardware"), "r2 r3 r5 r7 r8");
    EXPECT_EQ(this->filtered("tags:has:data"), "r4 r5");
    EXPECT_EQ(this->filtered("tags:empty"), "r7 r8");
    EXPECT_EQ(this->filtered("tags:notempty"), "r1 r2 r3 r4 r5 r6");
    EXPECT_EQ(this->filtered("spec:empty"), "r1 r2 r3 r4 r5 r6 r7 r8");
}

TEST_F(RowEngineTest, DateFilters) {
    EXPECT_EQ(this->filtered("due:is:2026-12-07"), "r2 r8");
    EXPECT_EQ(this->filtered("due:before:2026-12-10"), "r2 r5 r8");
    EXPECT_EQ(this->filtered("due:after:2026-12-18"), "r1 r4");
    EXPECT_EQ(this->filtered("due:empty"), "r6 r7");
    EXPECT_EQ(this->filtered("due:notempty"), "r1 r2 r3 r4 r5 r8");
    EXPECT_EQ(this->filtered("due:is:today+2"), "r2 r8"); // today is 2026-12-05
    EXPECT_EQ(this->filtered("due:before:today"), "r5");
    EXPECT_EQ(this->filtered("due:after:today+15"), "r4");
    EXPECT_EQ(this->filtered("due:after:today-30"), "r1 r2 r3 r4 r5 r8");
}

TEST_F(RowEngineTest, CheckboxAndRatingFilters) {
    EXPECT_EQ(this->filtered("done:is:true"), "r4 r5");
    EXPECT_EQ(this->filtered("done:is:false"), "r1 r2 r3 r6 r7 r8");
    EXPECT_EQ(this->filtered("stars:eq:5"), "r2 r5");
    EXPECT_EQ(this->filtered("stars:gte:4"), "r1 r2 r5");
    EXPECT_EQ(this->filtered("stars:lt:4"), "r3 r4 r6 r7 r8"); // no stars = 0
    EXPECT_EQ(this->filtered("stars:eq:0"), "r4 r6 r7 r8");
}

TEST_F(RowEngineTest, FiltersAreAnded) {
    RowQuery query;

    query.filters = std::vector<xnote::notebook::tables::Filter>{RowEngine::parseFilter("status:is:In progress"), RowEngine::parseFilter("budget:gt:200")};
    EXPECT_EQ(ids(this->run(query)), "r1");
    query.filters = std::vector<xnote::notebook::tables::Filter>{RowEngine::parseFilter("tags:has:hardware"), RowEngine::parseFilter("done:is:true"), RowEngine::parseFilter("owner:is:Wanjiru")};
    EXPECT_EQ(ids(this->run(query)), "r4");
    query.filters = std::vector<xnote::notebook::tables::Filter>{RowEngine::parseFilter("status:is:Done"), RowEngine::parseFilter("status:is:Idea")};
    EXPECT_EQ(ids(this->run(query)), "");
}

TEST_F(RowEngineTest, ViewFiltersApplyUnlessReplaced) {
    RowQuery query;

    query.view = "board"; // budget > 100
    EXPECT_EQ(ids(this->run(query)), "r1 r2 r4 r6 r8");
    query.filters = std::vector<xnote::notebook::tables::Filter>{}; // replaced by none
    EXPECT_EQ(ids(this->run(query)).size(), std::string("r1 r2 r3 r4 r5 r6 r7 r8").size());
    query.filters = std::vector<xnote::notebook::tables::Filter>{RowEngine::parseFilter("budget:lt:100")};
    EXPECT_EQ(ids(this->run(query)), "r3 r5");
}

/* ------------------------------- search ------------------------------- */

TEST_F(RowEngineTest, SearchWordsAreAnded) {
    RowQuery query;

    query.q = "logger";
    EXPECT_EQ(ids(this->run(query)), "r2 r3");
    query.q = "field v10";
    EXPECT_EQ(ids(this->run(query)), "r2");
    query.q = "ETUDE";
    EXPECT_EQ(ids(this->run(query)), "r4");
    query.q = "tomas data"; // two cells of one row
    EXPECT_EQ(ids(this->run(query)), "r5");
    query.q = "2027";
    EXPECT_EQ(ids(this->run(query)), "r4");
    query.q = "nothing like this";
    EXPECT_EQ(ids(this->run(query)), "");
    query.q = "   ";
    EXPECT_EQ(this->run(query).total, 8u);
}

TEST_F(RowEngineTest, SearchReadsEveryLanguageOfAText) {
    Table table;
    std::vector<Row> rows;
    xnote::storage::Record record;

    (void)TableCheck::table(TABLE, nullptr, table);
    table.id = "projects";
    record.id = "projects.b1";
    record.data = TableCheck::row(table, R"({"table":"projects","cells":{"name":{"en":"Boat","fr":"Bateau"}}})");
    rows.push_back(TableCheck::readRow(table, record));
    RowQuery query;

    query.q = "bateau";
    query.lang = "en";
    EXPECT_EQ(RowEngine::run(table, rows, query, nullptr, 1).total, 1u);
    query.q = "boat";
    EXPECT_EQ(RowEngine::run(table, rows, query, nullptr, 1).total, 1u);
    query.filters = std::vector<xnote::notebook::tables::Filter>{RowEngine::parseFilter("name:contains:bateau")};
    query.q = "";
    EXPECT_EQ(RowEngine::run(table, rows, query, nullptr, 1).total, 1u);
    query.filters = std::vector<xnote::notebook::tables::Filter>{RowEngine::parseFilter("name:eq:Bateau")};
    query.lang = "fr";
    EXPECT_EQ(RowEngine::run(table, rows, query, nullptr, 1).total, 1u);
    query.lang = "en";
    EXPECT_EQ(RowEngine::run(table, rows, query, nullptr, 1).total, 0u); // eq reads the shown language
}

TEST_F(RowEngineTest, SearchReadsTheLabelsOfRelations) {
    this->add("r9", R"({"name":"Linked","spec":["home","about"]})");
    const xnote::notebook::tables::Labels labels = [](const xnote::notebook::tables::Column&, const std::string& id) {return id == "home" ? std::string("Harbour Home") : std::string("About us");};
    RowQuery query;

    query.q = "harbour";
    EXPECT_EQ(ids(RowEngine::run(this->_table, this->_rows, query, labels, 1)), "r9");
}

/* ------------------------------- sorts ------------------------------- */

TEST_F(RowEngineTest, NumbersSortNumericallyAndEmptiesGoLast) {
    EXPECT_EQ(this->sorted("budget:asc"), "r5 r3 r2 r8 r4 r6 r1 r7"); // r2 before r8: stable
    EXPECT_EQ(this->sorted("budget:desc"), "r1 r6 r4 r2 r8 r3 r5 r7"); // the empty one last in both directions
}

TEST_F(RowEngineTest, TextSortsFoldedAndNatural) {
    EXPECT_EQ(this->sorted("name:asc"), "r7 r4 r3 r2 r1 r5 r6 r8"); // dashboard, etude, v2 before v10, hull, nightly, solar, zebra
    EXPECT_EQ(this->sorted("name:desc"), "r8 r6 r5 r1 r2 r3 r4 r7");
}

TEST_F(RowEngineTest, ChoicesSortInTheOrderOfTheOptions) {
    EXPECT_EQ(this->sorted("status:asc"), "r6 r3 r4 r1 r2 r5 r8 r7"); // Idea, Planned, In progress, Done, then Archived, then none
    EXPECT_EQ(this->sorted("status:desc"), "r8 r5 r1 r2 r3 r4 r6 r7"); // reversed: the value outside the options first, the empty one still last
}

TEST_F(RowEngineTest, SeveralSortsBreakTies) {
    EXPECT_EQ(this->sorted("status:asc budget:desc"), "r6 r4 r3 r1 r2 r5 r8 r7");
    EXPECT_EQ(this->sorted("owner:asc due:desc"), "r1 r8 r3 r2 r5 r4 r6 r7");
}

TEST_F(RowEngineTest, DatesRatingsAndCheckboxesSort) {
    EXPECT_EQ(this->sorted("due:asc"), "r5 r2 r8 r3 r1 r4 r6 r7");
    EXPECT_EQ(this->sorted("due:desc"), "r4 r1 r3 r2 r8 r5 r6 r7");
    EXPECT_EQ(this->sorted("stars:desc"), "r2 r5 r1 r3 r4 r6 r7 r8");
    EXPECT_EQ(this->sorted("done:desc"), "r4 r5 r1 r2 r3 r6 r7 r8"); // a checkbox has no "empty": false is a value
    EXPECT_EQ(this->sorted("done:asc"), "r1 r2 r3 r6 r7 r8 r4 r5");
}

TEST_F(RowEngineTest, RecordTimesSort) {
    EXPECT_EQ(this->sorted("@created:desc"), "r8 r7 r6 r5 r4 r3 r2 r1");
    EXPECT_EQ(this->sorted("@updated:asc"), "r1 r2 r3 r4 r5 r6 r7 r8");
}

TEST_F(RowEngineTest, ViewSortsApplyUnlessReplaced) {
    RowQuery query;

    query.view = "all"; // budget desc
    EXPECT_EQ(ids(this->run(query)), "r1 r6 r4 r2 r8 r3 r5 r7");
    query.sorts = std::vector<xnote::notebook::tables::Sort>{};
    EXPECT_EQ(ids(this->run(query)), "r1 r2 r3 r4 r5 r6 r7 r8");
}

TEST_F(RowEngineTest, FilterThenSort) {
    RowQuery query;

    query.filters = std::vector<xnote::notebook::tables::Filter>{RowEngine::parseFilter("tags:has:hardware")};
    query.sorts = std::vector<xnote::notebook::tables::Sort>{RowEngine::parseSort("budget:asc")};
    EXPECT_EQ(ids(this->run(query)), "r4 r6 r1");
}

/* ------------------------------- groups ------------------------------- */

TEST_F(RowEngineTest, GroupsFollowTheOptionsThenTheOthersThenNone) {
    RowQuery query;

    query.group = "status";
    const RowAnswer answer = this->run(query);

    ASSERT_TRUE(answer.grouped);
    ASSERT_EQ(answer.groups.size(), 6u);
    EXPECT_EQ(answer.groups[0].key, "Idea");
    EXPECT_EQ(answer.groups[0].count, 1u);
    EXPECT_EQ(answer.groups[1].key, "Planned");
    EXPECT_EQ(answer.groups[1].count, 2u);
    EXPECT_EQ(answer.groups[2].key, "In progress");
    EXPECT_EQ(answer.groups[3].key, "Done");
    EXPECT_EQ(answer.groups[4].key, "Archived"); // outside the options
    EXPECT_EQ(answer.groups[5].key, "");
    EXPECT_EQ(answer.groups[5].count, 1u);
    EXPECT_EQ(answer.total, 8u);
}

TEST_F(RowEngineTest, AKanbanViewGroupsByItsColumn) {
    RowQuery query;

    query.view = "board";
    const RowAnswer answer = this->run(query);

    EXPECT_TRUE(answer.grouped);
    EXPECT_EQ(answer.groups.size(), 6u); // Idea, Planned, In progress, Done, Archived, none
}

TEST_F(RowEngineTest, ALaneIsOneGroup) {
    RowQuery query;

    query.group = "status";
    query.key = "Planned";
    RowAnswer answer = this->run(query);

    EXPECT_EQ(ids(answer), "r3 r4");
    EXPECT_EQ(answer.total, 2u);
    EXPECT_EQ(answer.groups.size(), 6u); // the counts stay those of every lane
    query.key = "";
    EXPECT_EQ(ids(this->run(query)), "r7");
    query.key = "Nowhere";
    EXPECT_EQ(ids(this->run(query)), "");
}

TEST_F(RowEngineTest, AMultiselectRowIsInEachOfItsGroups) {
    RowQuery query;

    query.group = "tags";
    const RowAnswer answer = this->run(query);
    std::map<std::string, std::size_t> counts;

    for (const xnote::notebook::tables::RowGroup& group: answer.groups) counts[group.key] = group.count;
    EXPECT_EQ(counts["hardware"], 3u);
    EXPECT_EQ(counts["software"], 2u);
    EXPECT_EQ(counts["data"], 2u);
    EXPECT_EQ(counts["admin"], 1u);
    EXPECT_EQ(counts[""], 2u); // r7 and r8
    query.key = "data";
    EXPECT_EQ(ids(this->run(query)), "r4 r5");
}

TEST_F(RowEngineTest, CheckboxAndRatingGroups) {
    RowQuery query;

    query.group = "done";
    RowAnswer answer = this->run(query);

    ASSERT_EQ(answer.groups.size(), 2u);
    EXPECT_EQ(answer.groups[0].key, "true");
    EXPECT_EQ(answer.groups[0].count, 2u);
    EXPECT_EQ(answer.groups[1].count, 6u);
    query.group = "stars";
    answer = this->run(query);
    ASSERT_EQ(answer.groups.size(), 6u);
    EXPECT_EQ(answer.groups[0].key, "5");
    EXPECT_EQ(answer.groups[0].count, 2u);
    EXPECT_EQ(answer.groups[5].key, "0");
    EXPECT_EQ(answer.groups[5].count, 4u);
}

TEST_F(RowEngineTest, GroupsCountTheMatchingRowsOnly) {
    RowQuery query;

    query.group = "status";
    query.filters = std::vector<xnote::notebook::tables::Filter>{RowEngine::parseFilter("budget:gt:100")};
    const RowAnswer answer = this->run(query);

    EXPECT_EQ(answer.groups[0].count, 1u); // Idea
    EXPECT_EQ(answer.groups[1].count, 1u); // Planned: r4 only
}

/* ------------------------------- summaries ------------------------------- */

TEST_F(RowEngineTest, Summaries) {
    RowQuery query;

    for (const char* spec: {"budget:sum", "budget:average", "budget:min", "budget:max", "budget:count", "budget:empty", "due:earliest", "due:latest", "done:checked", "tags:unique", "stars:average", "stars:count", "name:unique", "budget:none"})
        query.sums.push_back(RowEngine::parseSum(spec));
    const RowAnswer answer = this->run(query);
    ASSERT_EQ(answer.summaries.size(), 13u); // "none" gives nothing
    EXPECT_EQ(answer.summaries[0].second, "1520");
    EXPECT_EQ(answer.summaries[1].second, "217.14");
    EXPECT_EQ(answer.summaries[2].second, "0");
    EXPECT_EQ(answer.summaries[3].second, "600");
    EXPECT_EQ(answer.summaries[4].second, "7");
    EXPECT_EQ(answer.summaries[5].second, "1");
    EXPECT_EQ(answer.summaries[6].second, "\"2026-11-15\"");
    EXPECT_EQ(answer.summaries[7].second, "\"2027-01-05\"");
    EXPECT_EQ(answer.summaries[8].second, "2");
    EXPECT_EQ(answer.summaries[9].second, "4");
    EXPECT_EQ(answer.summaries[10].second, "4.25");
    EXPECT_EQ(answer.summaries[11].second, "4");
    EXPECT_EQ(answer.summaries[12].second, "8");
}

TEST_F(RowEngineTest, SummariesCoverTheWholeViewNotTheLane) {
    RowQuery query;

    query.group = "status";
    query.key = "Done";
    query.sums.push_back(RowEngine::parseSum("budget:sum"));
    const RowAnswer answer = this->run(query);

    EXPECT_EQ(ids(answer), "r5");
    EXPECT_EQ(answer.summaries[0].second, "1520");
}

TEST_F(RowEngineTest, SummariesOfNothingAreNull) {
    RowQuery query;

    query.filters = std::vector<xnote::notebook::tables::Filter>{RowEngine::parseFilter("name:eq:nothing")};
    query.sums.push_back(RowEngine::parseSum("budget:average"));
    query.sums.push_back(RowEngine::parseSum("budget:max"));
    query.sums.push_back(RowEngine::parseSum("due:earliest"));
    query.sums.push_back(RowEngine::parseSum("budget:sum"));
    const RowAnswer answer = this->run(query);

    EXPECT_EQ(answer.summaries[0].second, "null");
    EXPECT_EQ(answer.summaries[1].second, "null");
    EXPECT_EQ(answer.summaries[2].second, "null");
    EXPECT_EQ(answer.summaries[3].second, "0");
}

/* ------------------------------- pages and cells ------------------------------- */

TEST_F(RowEngineTest, Paging) {
    RowQuery query;

    query.limit = 3;
    RowAnswer answer = this->run(query);

    EXPECT_EQ(ids(answer), "r1 r2 r3");
    EXPECT_EQ(answer.next, 3u);
    EXPECT_EQ(answer.total, 8u);
    query.offset = answer.next;
    answer = this->run(query);
    EXPECT_EQ(ids(answer), "r4 r5 r6");
    EXPECT_EQ(answer.next, 6u);
    query.offset = answer.next;
    answer = this->run(query);
    EXPECT_EQ(ids(answer), "r7 r8");
    EXPECT_EQ(answer.next, 0u);
    query.offset = 50;
    EXPECT_EQ(ids(this->run(query)), "");
}

TEST_F(RowEngineTest, PagesFollowTheSort) {
    RowQuery query;

    query.limit = 3;
    query.sorts = std::vector<xnote::notebook::tables::Sort>{RowEngine::parseSort("budget:desc")};
    EXPECT_EQ(ids(this->run(query)), "r1 r6 r4");
    query.offset = 3;
    EXPECT_EQ(ids(this->run(query)), "r2 r8 r3");
}

TEST_F(RowEngineTest, OnlyTheCellsAsked) {
    RowQuery query;

    query.cols = {"status"};
    query.limit = 1;
    const RowAnswer answer = this->run(query);

    EXPECT_EQ(answer.rows[0].data, R"({"table":"projects","cells":{"name":"Hull v2","status":"In progress"}})"); // the title is always there
}

TEST_F(RowEngineTest, RowsComeBackAsStored) {
    const RowAnswer answer = this->run();

    EXPECT_EQ(answer.rows[3].data, this->_rows[3].record.data);
    EXPECT_EQ(answer.rows[3].id, "projects.r4");
}

/* ------------------------------- refusals ------------------------------- */

TEST_F(RowEngineTest, RefusedQueries) {
    tests::tools::expectCode([&] {(void)this->filtered("name:gt:3");}, ExternalCode::NotebookTableQuery); // the operator does not fit the type
    tests::tools::expectCode([&] {(void)this->filtered("done:empty");}, ExternalCode::NotebookTableQuery);
    tests::tools::expectCode([&] {(void)this->filtered("ghost:eq:1");}, ExternalCode::NotebookTableColumn);
    tests::tools::expectCode([&] {(void)this->filtered("budget:gt:many");}, ExternalCode::NotebookTableQuery);
    tests::tools::expectCode([&] {(void)this->filtered("due:is:soon");}, ExternalCode::NotebookTableQuery);
    tests::tools::expectCode([&] {(void)this->filtered("due:is:2026-02-30");}, ExternalCode::NotebookTableQuery);
    tests::tools::expectCode([&] {(void)this->filtered("due:is:today+x");}, ExternalCode::NotebookTableQuery);
    tests::tools::expectCode([&] {(void)this->filtered("done:is:maybe");}, ExternalCode::NotebookTableQuery);
    tests::tools::expectCode([&] {(void)this->sorted("ghost:asc");}, ExternalCode::NotebookTableColumn);
    RowQuery query;

    query.group = "name"; // a text cannot group
    tests::tools::expectCode([&] {(void)this->run(query);}, ExternalCode::NotebookTableQuery);
    query.group = "ghost";
    tests::tools::expectCode([&] {(void)this->run(query);}, ExternalCode::NotebookTableColumn);
    query = RowQuery();
    query.key = "x"; // a lane without a group
    tests::tools::expectCode([&] {(void)this->run(query);}, ExternalCode::NotebookTableQuery);
    query = RowQuery();
    query.view = "nope";
    tests::tools::expectCode([&] {(void)this->run(query);}, ExternalCode::NotebookTableQuery);
    query = RowQuery();
    query.limit = 0;
    tests::tools::expectCode([&] {(void)this->run(query);}, ExternalCode::NotebookTableQuery);
    query.limit = 1001;
    tests::tools::expectCode([&] {(void)this->run(query);}, ExternalCode::NotebookTableQuery);
    query = RowQuery();
    query.cols = {"ghost"};
    tests::tools::expectCode([&] {(void)this->run(query);}, ExternalCode::NotebookTableColumn);
    query = RowQuery();
    query.sums.push_back({"name", "sum"});
    tests::tools::expectCode([&] {(void)this->run(query);}, ExternalCode::NotebookTableQuery);
    query = RowQuery();
    query.today = "tomorrow";
    tests::tools::expectCode([&] {(void)this->run(query);}, ExternalCode::NotebookTableQuery);
    query = RowQuery();
    query.q = std::string(257, 'x');
    tests::tools::expectCode([&] {(void)this->run(query);}, ExternalCode::NotebookTableQuery);
    query = RowQuery();
    query.q = "a b c d e f g h i j k l m n o p q";
    tests::tools::expectCode([&] {(void)this->run(query);}, ExternalCode::NotebookTableQuery);
}

TEST_F(RowEngineTest, TooManyFiltersOrSorts) {
    RowQuery query;

    query.filters = std::vector<xnote::notebook::tables::Filter>(21, RowEngine::parseFilter("name:notempty"));
    tests::tools::expectCode([&] {(void)this->run(query);}, ExternalCode::NotebookTableQuery);
    query = RowQuery();
    query.sorts = std::vector<xnote::notebook::tables::Sort>(9, RowEngine::parseSort("name:asc"));
    tests::tools::expectCode([&] {(void)this->run(query);}, ExternalCode::NotebookTableQuery);
}

/* ------------------------------- ten thousand rows ------------------------------- */

TEST_F(RowEngineTest, TenThousandRowsStayFast) {
    const char* status[] = {"Idea", "Planned", "In progress", "Done"};

    this->_rows.clear();
    for (int i = 0; i < 10000; i++)
        this->add("n" + std::to_string(i), R"({"name":"Item )" + std::to_string(i * 7919 % 10000) + R"(","status":")" + status[i % 4] + R"(","budget":)" + std::to_string(i * 31 % 1000) + R"(,"due":"2026-)" + (i % 12 < 9 ? "0" : "") + std::to_string(i % 12 + 1) + "-" + (i % 28 < 9 ? "0" : "") + std::to_string(i % 28 + 1) + R"(","tags":[")" + (i % 2 ? "hardware" : "software") + R"("],"stars":)" + std::to_string(i % 6) + "}");
    RowQuery query;

    query.filters = std::vector<xnote::notebook::tables::Filter>{RowEngine::parseFilter("status:neq:Done"), RowEngine::parseFilter("budget:gte:200"), RowEngine::parseFilter("tags:has:hardware")};
    query.sorts = std::vector<xnote::notebook::tables::Sort>{RowEngine::parseSort("status:asc"), RowEngine::parseSort("name:desc")};
    query.group = "status";
    query.sums.push_back(RowEngine::parseSum("budget:sum"));
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    const RowAnswer answer = this->run(query);
    const long long took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();

    RecordProperty("query_ms_10000_rows", std::to_string(took));
    std::printf("[ timing ] 3 filters, 2 sorts, a group and a sum on 10000 rows: %lld ms\n", static_cast<long long>(took));
    EXPECT_EQ(answer.tableRows, 10000u);
    EXPECT_EQ(answer.rows.size(), 100u);
    EXPECT_GT(answer.total, 1000u);
    EXPECT_LT(took, 1500) << "Debug build, shared machine: the contract asks for 300 ms on a quiet one";
    query.q = "item 77";
    query.sorts = std::vector<xnote::notebook::tables::Sort>{};
    const std::chrono::steady_clock::time_point second = std::chrono::steady_clock::now();
    (void)this->run(query);
    EXPECT_LT(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - second).count(), 1500);
}
