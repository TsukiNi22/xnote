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
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/content/Check.hpp"
#include "xnote/notebook/content/Links.hpp"
#include "xnote/notebook/NotebookType.hpp"
#include "xnote/notebook/content/Days.hpp"
#include "xnote/notebook/content/Page.hpp"
#include "xnote/notebook/Agenda.hpp"
#include <string_view>
#include <algorithm>
#include <optional>
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

namespace {

using xnote::notebook::Limits;
using xnote::storage::Record;

[[noreturn]] void invalid(const std::string& path, const std::string& rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookInvalid, path + ": " + rule);
}

void checkDate(const std::string& value, const char* path)
{
    if (!xnote::notebook::Check::isDate(value)) invalid(path, "must be a date YYYY-MM-DD");
}

// Every live record of a kind, page after page; `rev` = the change number of the first page
std::vector<Record> all(const xnote::notebook::IRecords& records, const std::string& kind, std::uint64_t& rev)
{
    std::vector<Record> out;
    xnote::storage::Query query;
    bool first = true;

    query.kind = kind;
    query.limit = 500;
    do {
        xnote::storage::Page page = records.list(query);

        if (first) rev = page.rev;
        first = false;
        for (Record& record: page.records) out.push_back(std::move(record));
        query.cursor = page.next;
    } while (!query.cursor.empty());
    return out;
}

std::string text(const Record& record, const char* key)
{
    return xnote::notebook::Page::string(record.data, key);
}

// Folded tag comparison (ASCII case)
bool hasTag(const Record& record, const std::string& tag)
{
    const std::string wanted = xnote::notebook::Links::fold(tag);

    for (const std::string& value: xnote::notebook::Page::list(record.data, "tags"))
        if (xnote::notebook::Links::fold(value) == wanted) return true;
    return false;
}

// ---------- Range ---------- //
// Keep the first records of a list over the agenda limit and say it
void capList(std::vector<Record>& list, xnote::notebook::Range& out)
{
    if (list.size() <= Limits::agenda) return;
    list.resize(Limits::agenda);
    out.truncated = true;
}

// The events that touch the range, by day, time then title
void addEvents(const xnote::notebook::IRecords& records, const std::string& from, const std::string& to, xnote::notebook::Range& out)
{
    for (Record& record: all(records, "calendar", out.rev)) {
        const std::string start = text(record, "date");
        const std::string end = text(record, "end");

        if (start <= to && (end.empty() ? start : end) >= from) out.events.push_back(std::move(record));
    }
    std::sort(out.events.begin(), out.events.end(), [](const Record& a, const Record& b) {
        const std::string da = text(a, "date");
        const std::string db = text(b, "date");
        const std::string ta = text(a, "time");
        const std::string tb = text(b, "time");

        if (da != db) return da < db;
        if (ta != tb) return ta < tb; // all day (empty) first
        return text(a, "title") < text(b, "title");
    });
    capList(out.events, out);
}

// The tasks due in the range, by day, priority then title
void addTasks(const xnote::notebook::IRecords& records, const std::string& from, const std::string& to, xnote::notebook::Range& out)
{
    for (Record& record: all(records, "tasks", out.rev)) {
        const std::string due = text(record, "due");

        if (!due.empty() && due >= from && due <= to) out.tasks.push_back(std::move(record));
    }
    std::sort(out.tasks.begin(), out.tasks.end(), [](const Record& a, const Record& b) {
        const std::string da = text(a, "due");
        const std::string db = text(b, "due");
        const std::int64_t pa = xnote::notebook::Page::integer(a.data, "priority", 2);
        const std::int64_t pb = xnote::notebook::Page::integer(b.data, "priority", 2);

        if (da != db) return da < db;
        if (pa != pb) return pa < pb;
        return text(a, "title") < text(b, "title");
    });
    capList(out.tasks, out);
}

// The journal entries of the range, oldest first
void addJournal(const xnote::notebook::IRecords& records, const std::string& from, const std::string& to, xnote::notebook::Range& out)
{
    for (Record& record: all(records, "journal", out.rev)) {
        const std::string day = text(record, "date");

        if (day >= from && day <= to) out.journal.push_back(std::move(record));
    }
    std::sort(out.journal.begin(), out.journal.end(), [](const Record& a, const Record& b) {return text(a, "date") < text(b, "date");});
}

} // namespace

std::string xnote::notebook::Agenda::state(const std::string_view data, const std::string& today)
{
    if (Page::boolean(data, "done")) return "done";
    const std::string due = Page::string(data, "due");

    if (due.empty()) return "someday";
    if (due < today) return "overdue";
    if (due == today) return "today";
    return due <= Days::add(today, 7) ? "week" : "later";
}

xnote::notebook::Range xnote::notebook::Agenda::range(const xnote::notebook::IRecords& records, const std::string& from, const std::string& to, const bool events, const bool tasks, const bool journal)
{
    xnote::notebook::Range out;

    checkDate(from, "from");
    checkDate(to, "to");
    if (to < from) invalid("to", "must not be before from");
    if (Days::number(to) - Days::number(from) + 1 > Limits::rangeDays)
        throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookLimit, "to: over " + std::to_string(Limits::rangeDays) + " days");
    out.rev = 0;
    if (events) addEvents(records, from, to, out);
    if (tasks) addTasks(records, from, to, out);
    if (journal) addJournal(records, from, to, out);
    return out;
}

xnote::notebook::Found xnote::notebook::Agenda::tasks(const xnote::notebook::IRecords& records, const xnote::notebook::TaskQuery& query)
{
    xnote::notebook::Found out;
    const std::string today = query.today.empty() ? Check::today() : query.today;
    std::vector<std::string> keys; // what a task must name to belong to the page: its id and its titles

    checkDate(today, "today");
    if (!query.from.empty()) checkDate(query.from, "from");
    if (!query.to.empty()) checkDate(query.to, "to");
    if (query.sort != "due" && query.sort != "priority" && query.sort != "title" && query.sort != "created") invalid("sort", "must be due, priority, title or created");
    for (const std::string& state: query.states)
        if (state != "open" && state != "overdue" && state != "today" && state != "week" && state != "later" && state != "someday" && state != "done") invalid("state", "unknown state '" + state.substr(0, 16) + "'");
    if (!query.page.empty()) {
        const std::optional<Record> page = records.get("pages", query.page);

        keys.push_back(Links::fold(query.page));
        if (page.has_value()) for (const std::string& title: Page::titles(page->data)) keys.push_back(Links::fold(title));
    }
    for (Record& record: all(records, "tasks", out.rev)) {
        const std::string state = Agenda::state(record.data, today);
        const std::string due = text(record, "due");
        bool keep = query.states.empty();

        for (const std::string& wanted: query.states) keep = keep || wanted == state || (wanted == "open" && state != "done");
        if (!keep) continue;
        if (!query.tag.empty() && !hasTag(record, query.tag)) continue;
        if (!query.from.empty() && (due.empty() || due < query.from)) continue;
        if (!query.to.empty() && (due.empty() || due > query.to)) continue;
        if (!query.page.empty()) {
            bool linked = std::find(keys.begin(), keys.end(), Links::fold(text(record, "page"))) != keys.end();

            for (const Link& link: Page::links(record.data, "note")) linked = linked || std::find(keys.begin(), keys.end(), Links::fold(link.target)) != keys.end();
            if (!linked) continue;
        }
        out.records.push_back(std::move(record));
    }
    const std::string sort = query.sort;

    std::stable_sort(out.records.begin(), out.records.end(), [&sort](const Record& a, const Record& b) {
        const std::string da = text(a, "due");
        const std::string db = text(b, "due");
        const std::int64_t pa = Page::integer(a.data, "priority", 2);
        const std::int64_t pb = Page::integer(b.data, "priority", 2);

        if (sort == "created") return a.created < b.created;
        if (sort == "title") return text(a, "title") < text(b, "title");
        if (sort == "priority") {
            if (pa != pb) return pa < pb;
            if (da != db) return da.empty() ? false : (db.empty() ? true : da < db);
            return text(a, "title") < text(b, "title");
        }
        if (da != db) return da.empty() ? false : (db.empty() ? true : da < db); // no due last
        if (pa != pb) return pa < pb;
        return text(a, "title") < text(b, "title");
    });
    return out;
}

xnote::notebook::Found xnote::notebook::Agenda::journal(const xnote::notebook::IRecords& records, const xnote::notebook::JournalQuery& query)
{
    xnote::notebook::Found out;

    if (!query.from.empty()) checkDate(query.from, "from");
    if (!query.to.empty()) checkDate(query.to, "to");
    if (query.mood < -1 || query.mood > 5) invalid("mood", "must be from 0 to 5");
    for (Record& record: all(records, "journal", out.rev)) {
        const std::string day = text(record, "date");

        if (!query.from.empty() && day < query.from) continue;
        if (!query.to.empty() && day > query.to) continue;
        if (!query.tag.empty() && !hasTag(record, query.tag)) continue;
        if (query.mood >= 0 && Page::integer(record.data, "mood", 0) != query.mood) continue;
        out.records.push_back(std::move(record));
    }
    const bool up = query.ascending;

    std::sort(out.records.begin(), out.records.end(), [up](const Record& a, const Record& b) {return up ? text(a, "date") < text(b, "date") : text(a, "date") > text(b, "date");});
    return out;
}
