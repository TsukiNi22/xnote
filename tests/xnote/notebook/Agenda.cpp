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
##  @file Agenda.cpp

File Description:
##  Unit tests of the Agenda: the calendar range, the task filter and the journal filter
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/content/Page.hpp"
#include "xnote/notebook/Agenda.hpp"
#include "tools/FakeRecords.hpp"
#include "tools/ExpectCode.hpp"
#include <gtest/gtest.h>
#include <string>
#include <vector>

using Code = utils::exception::ExternalCode;
using xnote::notebook::Agenda;

namespace {

const xnote::storage::Author me;

class AgendaTest: public ::testing::Test {
    protected:
        tests::tools::FakeRecords _records;

        void add(const std::string& kind, const std::string& id, const std::string& data)
        {
            (void)this->_records.create(kind, data, me, id);
        }

        static std::vector<std::string> ids(const std::vector<xnote::storage::Record>& records)
        {
            std::vector<std::string> out;

            for (const xnote::storage::Record& record: records) out.push_back(record.id);
            return out;
        }
};

} // namespace

/* ------------------------------- range ------------------------------- */

TEST_F(AgendaTest, RangeAcrossMonthsAndYears) {
    this->add("calendar", "dec", R"({"title":"Dinner","date":"2026-12-09","time":"18:30"})");
    this->add("calendar", "holiday", R"({"title":"Holiday","date":"2026-12-28","end":"2027-01-03"})");
    this->add("calendar", "jan", R"({"title":"Trial","date":"2027-01-05"})");
    this->add("calendar", "feb", R"({"title":"Trip","date":"2027-02-12"})");
    this->add("calendar", "past", R"({"title":"Old","date":"2026-11-24"})");
    this->add("tasks", "t1", R"({"title":"Seeds","due":"2027-01-08","priority":3})");
    this->add("tasks", "t2", R"({"title":"Permit","due":"2026-12-30","priority":1})");
    this->add("tasks", "t3", R"({"title":"Someday"})");
    this->add("journal", "2026-12-31", R"({"date":"2026-12-31","body":"x"})");
    this->add("journal", "2027-01-02", R"({"date":"2027-01-02","body":"y"})");
    this->add("journal", "2027-02-01", R"({"date":"2027-02-01","body":"z"})");

    const xnote::notebook::Range range = Agenda::range(this->_records, "2026-12-01", "2027-01-31", true, true, true);

    EXPECT_EQ(AgendaTest::ids(range.events), (std::vector<std::string>{"dec", "holiday", "jan"}));
    EXPECT_EQ(AgendaTest::ids(range.tasks), (std::vector<std::string>{"t2", "t1"}));
    EXPECT_EQ(AgendaTest::ids(range.journal), (std::vector<std::string>{"2026-12-31", "2027-01-02"}));
    EXPECT_FALSE(range.truncated);
}

TEST_F(AgendaTest, MultiDayEventOverlapsBothEnds) {
    this->add("calendar", "holiday", R"({"title":"Holiday","date":"2026-12-28","end":"2027-01-03"})");

    EXPECT_EQ(Agenda::range(this->_records, "2027-01-03", "2027-01-10", true, false, false).events.size(), 1u);
    EXPECT_EQ(Agenda::range(this->_records, "2026-12-20", "2026-12-28", true, false, false).events.size(), 1u);
    EXPECT_TRUE(Agenda::range(this->_records, "2027-01-04", "2027-01-10", true, false, false).events.empty());
    EXPECT_TRUE(Agenda::range(this->_records, "2026-12-01", "2026-12-27", true, false, false).events.empty());
}

TEST_F(AgendaTest, EventsAreSortedAllDayFirst) {
    this->add("calendar", "b", R"({"title":"B","date":"2026-12-02","time":"14:00"})");
    this->add("calendar", "c", R"({"title":"C","date":"2026-12-02"})");
    this->add("calendar", "a", R"({"title":"A","date":"2026-12-02","time":"09:00"})");
    this->add("calendar", "z", R"({"title":"Z","date":"2026-12-01","time":"23:00"})");

    EXPECT_EQ(AgendaTest::ids(Agenda::range(this->_records, "2026-12-01", "2026-12-31", true, false, false).events), (std::vector<std::string>{"z", "c", "a", "b"}));
}

TEST_F(AgendaTest, ShowKeepsTheListsAsked) {
    this->add("calendar", "e", R"({"title":"E","date":"2026-12-02"})");
    this->add("tasks", "t", R"({"title":"T","due":"2026-12-02"})");

    const xnote::notebook::Range range = Agenda::range(this->_records, "2026-12-01", "2026-12-31", false, true, false);

    EXPECT_TRUE(range.events.empty());
    EXPECT_EQ(range.tasks.size(), 1u);
}

TEST_F(AgendaTest, RangeRules) {
    tests::tools::expectCode([&] {(void)Agenda::range(this->_records, "2026-12-05", "2026-12-04", true, true, true);}, Code::NotebookInvalid);
    tests::tools::expectCode([&] {(void)Agenda::range(this->_records, "2026-02-30", "2026-12-04", true, true, true);}, Code::NotebookInvalid);
    tests::tools::expectCode([&] {(void)Agenda::range(this->_records, "2026-01-01", "2027-01-02", true, true, true);}, Code::NotebookLimit); // 367 days
    EXPECT_NO_THROW((void)Agenda::range(this->_records, "2026-01-01", "2026-12-31", true, true, true)); // 365 days
    EXPECT_NO_THROW((void)Agenda::range(this->_records, "2028-01-01", "2028-12-31", true, true, true)); // 366 days of a leap year
}

/* ------------------------------- tasks ------------------------------- */

TEST_F(AgendaTest, TaskStates) {
    EXPECT_EQ(Agenda::state(R"({"title":"x","done":true,"due":"2020-01-01"})", "2026-12-04"), "done");
    EXPECT_EQ(Agenda::state(R"({"title":"x"})", "2026-12-04"), "someday");
    EXPECT_EQ(Agenda::state(R"({"title":"x","due":"2026-12-03"})", "2026-12-04"), "overdue");
    EXPECT_EQ(Agenda::state(R"({"title":"x","due":"2026-12-04"})", "2026-12-04"), "today");
    EXPECT_EQ(Agenda::state(R"({"title":"x","due":"2026-12-11"})", "2026-12-04"), "week");
    EXPECT_EQ(Agenda::state(R"({"title":"x","due":"2026-12-12"})", "2026-12-04"), "later");
    EXPECT_EQ(Agenda::state(R"({"title":"x","due":"2027-01-02"})", "2026-12-28"), "week"); // across the year
}

TEST_F(AgendaTest, TaskFilterAndSort) {
    this->add("tasks", "a", R"({"title":"Late","due":"2026-12-01","priority":2,"tags":["Ops"]})");
    this->add("tasks", "b", R"({"title":"Today","due":"2026-12-04","priority":1,"page":"Garden plan"})");
    this->add("tasks", "c", R"({"title":"Next","due":"2026-12-09","priority":3})");
    this->add("tasks", "d", R"({"title":"Never"})");
    this->add("tasks", "e", R"({"title":"Done","due":"2026-12-02","done":true})");
    this->add("tasks", "f", R"({"title":"Linked","due":"2026-12-20","priority":2,"note":"for [[Garden plan]]"})");
    this->add("pages", "garden", R"({"title":"Garden plan"})");

    xnote::notebook::TaskQuery query;
    query.today = "2026-12-04";

    EXPECT_EQ(AgendaTest::ids(Agenda::tasks(this->_records, query).records), (std::vector<std::string>{"a", "e", "b", "c", "f", "d"}));
    query.states = {"open"};
    EXPECT_EQ(AgendaTest::ids(Agenda::tasks(this->_records, query).records), (std::vector<std::string>{"a", "b", "c", "f", "d"}));
    query.states = {"overdue", "today"};
    EXPECT_EQ(AgendaTest::ids(Agenda::tasks(this->_records, query).records), (std::vector<std::string>{"a", "b"}));
    query.states = {"week", "someday", "done"};
    EXPECT_EQ(AgendaTest::ids(Agenda::tasks(this->_records, query).records), (std::vector<std::string>{"e", "c", "d"}));
    query.states.clear();
    query.sort = "priority";
    EXPECT_EQ(AgendaTest::ids(Agenda::tasks(this->_records, query).records).front(), "b");
    query.sort = "title";
    EXPECT_EQ(AgendaTest::ids(Agenda::tasks(this->_records, query).records).front(), "e"); // Done
    query.sort = "due";
    query.tag = "ops";
    EXPECT_EQ(AgendaTest::ids(Agenda::tasks(this->_records, query).records), (std::vector<std::string>{"a"}));
    query.tag.clear();
    query.page = "garden";
    EXPECT_EQ(AgendaTest::ids(Agenda::tasks(this->_records, query).records), (std::vector<std::string>{"b", "f"}));
    query.page.clear();
    query.from = "2026-12-02";
    query.to = "2026-12-09";
    EXPECT_EQ(AgendaTest::ids(Agenda::tasks(this->_records, query).records), (std::vector<std::string>{"e", "b", "c"}));
}

TEST_F(AgendaTest, TaskFilterRefusals) {
    xnote::notebook::TaskQuery query;

    query.states = {"later", "soon"};
    tests::tools::expectCode([&] {(void)Agenda::tasks(this->_records, query);}, Code::NotebookInvalid);
    query.states.clear();
    query.sort = "random";
    tests::tools::expectCode([&] {(void)Agenda::tasks(this->_records, query);}, Code::NotebookInvalid);
    query.sort = "due";
    query.from = "yesterday";
    tests::tools::expectCode([&] {(void)Agenda::tasks(this->_records, query);}, Code::NotebookInvalid);
}

/* ------------------------------- journal ------------------------------- */

TEST_F(AgendaTest, JournalFilter) {
    this->add("journal", "2026-12-03", R"({"date":"2026-12-03","mood":2,"tags":["health"]})");
    this->add("journal", "2026-12-04", R"({"date":"2026-12-04","mood":4,"tags":["ops"]})");
    this->add("journal", "2027-01-01", R"({"date":"2027-01-01","mood":4})");

    xnote::notebook::JournalQuery query;

    EXPECT_EQ(AgendaTest::ids(Agenda::journal(this->_records, query).records), (std::vector<std::string>{"2027-01-01", "2026-12-04", "2026-12-03"}));
    query.ascending = true;
    EXPECT_EQ(AgendaTest::ids(Agenda::journal(this->_records, query).records).front(), "2026-12-03");
    query.mood = 4;
    EXPECT_EQ(AgendaTest::ids(Agenda::journal(this->_records, query).records), (std::vector<std::string>{"2026-12-04", "2027-01-01"}));
    query.mood = -1;
    query.tag = "OPS";
    EXPECT_EQ(AgendaTest::ids(Agenda::journal(this->_records, query).records), (std::vector<std::string>{"2026-12-04"}));
    query.tag.clear();
    query.from = "2026-12-04";
    query.to = "2026-12-31";
    EXPECT_EQ(AgendaTest::ids(Agenda::journal(this->_records, query).records), (std::vector<std::string>{"2026-12-04"}));
    query.mood = 9;
    tests::tools::expectCode([&] {(void)Agenda::journal(this->_records, query);}, Code::NotebookInvalid);
}
