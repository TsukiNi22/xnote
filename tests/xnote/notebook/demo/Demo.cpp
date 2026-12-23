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
##  @file Demo.cpp

File Description:
##  Unit tests of the demo notebook
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/content/Links.hpp"
#include "xnote/notebook/content/Page.hpp"
#include "xnote/notebook/demo/Demo.hpp"
#include "tools/FakeRecords.hpp"
#include <gtest/gtest.h>
#include <yyjson.h>
#include <string>
#include <set>

using xnote::notebook::Demo;
using xnote::notebook::Notebook;

namespace {

std::size_t count(const std::string_view kind)
{
    yyjson_doc* doc = yyjson_read(Demo::data(kind).data(), Demo::data(kind).size(), YYJSON_READ_NOFLAG);
    const std::size_t size = yyjson_arr_size(yyjson_doc_get_root(doc));

    yyjson_doc_free(doc);
    return size;
}

} // namespace

TEST(Demo, DataOfAKind) {
    EXPECT_EQ(Demo::data("nothing"), "");
    for (const std::string_view kind: Notebook::kinds()) if (kind != "rows") EXPECT_GT(count(kind), 0u) << kind; // the rows are inline in the tables
    EXPECT_EQ(count("pages"), 23u);
}

TEST(Demo, SeedWritesEveryRecord) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);
    std::size_t expected = 0;

    for (const std::string_view kind: Notebook::kinds()) expected += count(kind);
    expected += 9 + 7 + 9; // the rows of the three demo tables are records of their own
    EXPECT_EQ(Demo::seed(notebook), expected);
    EXPECT_TRUE(records.get("rows", "projects.r1").has_value());
    EXPECT_TRUE(records.get("pages", "home").has_value()); // the ids of web/demo are kept
    EXPECT_TRUE(records.get("journal", "2026-12-02").has_value());
    EXPECT_TRUE(records.get("calendar", "ev1").has_value());
    EXPECT_EQ(records.get("pages", "home")->data.find("\"id\""), std::string::npos); // the id is not in the data
}

TEST(Demo, EveryLinkOfThePagesIsResolvedOrWaiting) {
    tests::tools::FakeRecords records;
    Notebook notebook(records);
    std::set<std::string> ids;

    (void)Demo::seed(notebook);
    for (const auto& record: records.list({"pages", "", 0, false}).records) ids.insert(record.id);
    for (const xnote::storage::Record& record: records.list({"pages", "", 0, false}).records)
        for (const std::string& target: notebook.outgoing("pages", record.id)) // two titles have no page on purpose: a link waiting for its page
            EXPECT_TRUE(ids.count(target) || target == "mooring-permits" || target == "tide-tables-2027") << record.id << " -> " << target;
    EXPECT_FALSE(notebook.backlinks("lanternfish-project").empty());
    EXPECT_FALSE(notebook.outgoing("pages", "home").empty());
}

TEST(Demo, AuthorIsFakeAndDataIsFake) {
    for (const std::string_view kind: Notebook::kinds()) {
        const std::string_view data = Demo::data(kind);

        EXPECT_EQ(data.find("PAUL"), std::string_view::npos);
        EXPECT_EQ(data.find("QuickN"), std::string_view::npos);
        for (std::size_t at = data.find("http"); at != std::string_view::npos; at = data.find("http", at + 1)) {
            const std::string_view url = data.substr(at, 60);
            EXPECT_TRUE(url.find(".example") != std::string_view::npos || url.find("example.org") != std::string_view::npos) << url;
        }
    }
}
