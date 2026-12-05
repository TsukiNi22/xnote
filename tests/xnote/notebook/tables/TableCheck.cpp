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
##  @file TableCheck.cpp

File Description:
##  Unit tests of the validation of the table and row records
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/tables/TableCheck.hpp"
#include "tools/ExpectCode.hpp"
#include <gtest/gtest.h>
#include <yyjson.h>
#include <string>

using xnote::notebook::tables::Table;
using xnote::notebook::tables::TableCheck;
using utils::exception::ExternalCode;

namespace {

const char* TABLE = R"({
  "name": {"en": "Projects", "fr": "Projets"},
  "icon": "kanban",
  "columns": [
    {"id": "name", "name": "Name", "type": "text"},
    {"id": "status", "name": "Status", "type": "select", "options": [" Idea ", "Done", "Idea"]},
    {"id": "due", "name": {"en": "Due"}, "type": "date"},
    {"id": "tags", "name": "Tags", "type": "multiselect"},
    {"id": "spec", "name": "Spec", "type": "relation"},
    {"id": "files", "name": "Files", "type": "file"},
    {"id": "done", "name": "Done", "type": "checkbox"}
  ],
  "views": [
    {"id": "all", "name": "All", "type": "table", "filters": [{"col": "status", "op": "is", "value": "Done"}], "sorts": [{"col": "due", "dir": "asc"}, {"col": "@created", "dir": "desc"}], "sum": {"due": "earliest"}, "hidden": ["tags"], "widths": {"status": 200}},
    {"id": "board", "name": "Board", "type": "kanban", "groupBy": "status"},
    {"id": "cal", "name": "Calendar", "type": "calendar", "dateCol": "due"},
    {"id": "gallery", "name": "Gallery", "type": "cards", "cover": "files"}
  ]
})";

// The table text with one replacement
std::string with(const std::string& from, const std::string& to)
{
    std::string text = TABLE;
    const std::size_t at = text.find(from);

    if (at == std::string::npos) ADD_FAILURE() << "no '" << from << "' in the table";
    else text.replace(at, from.size(), to);
    return text;
}

std::string write(const std::string& json, const Table* old = nullptr)
{
    Table out;

    return TableCheck::table(json, old, out);
}

Table parsed(void)
{
    Table out;

    (void)TableCheck::table(TABLE, nullptr, out);
    out.id = "projects";
    return out;
}

}

/* ------------------------------- table ------------------------------- */

TEST(TableCheck, ValidTableIsNormalized) {
    Table table;
    const std::string json = TableCheck::table(TABLE, nullptr, table);

    ASSERT_EQ(table.columns.size(), 7u);
    EXPECT_EQ(table.columns[0].id, "name");
    EXPECT_EQ(table.columns[1].options, (std::vector<std::string>{"Idea", "Done"})); // trimmed, no double
    EXPECT_EQ(table.views.size(), 4u);
    EXPECT_EQ(table.views[0].filters.size(), 1u);
    EXPECT_EQ(table.views[0].sorts.size(), 2u);
    EXPECT_EQ(table.views[1].groupBy, "status");
    EXPECT_NE(json.find(R"("options":["Idea","Done"])"), std::string::npos) << json;
    EXPECT_NE(json.find(R"("icon":"kanban")"), std::string::npos);
    EXPECT_NE(json.find(R"("tags")"), std::string::npos);
    // a choice always has its options, a view always its filters and sorts
    EXPECT_NE(json.find(R"({"id":"tags","name":"Tags","type":"multiselect","options":[]})"), std::string::npos) << json;
    EXPECT_NE(json.find(R"({"id":"board","name":"Board","type":"kanban","groupBy":"status","filters":[],"sorts":[]})"), std::string::npos) << json;
}

TEST(TableCheck, StoredTableIsReadAgain) {
    const std::string json = write(TABLE);
    const Table table = TableCheck::parse(json, "projects");

    EXPECT_EQ(table.id, "projects");
    EXPECT_EQ(table.columns.size(), 7u);
    EXPECT_EQ(table.views.size(), 4u);
}

TEST(TableCheck, UnknownMembersStay) {
    const std::string json = write(with(R"("icon": "kanban",)", R"("icon": "kanban", "future": {"a": [1, 2]},)"));

    EXPECT_NE(json.find(R"("future":{"a":[1,2]})"), std::string::npos) << json;
}

TEST(TableCheck, RowsInTheTableAreRefused) {
    tests::tools::expectCode([] {(void)write(with(R"("icon": "kanban",)", R"("rows": [], "icon": "kanban",)"));}, ExternalCode::NotebookInvalid);
}

TEST(TableCheck, NameIsRequiredAndShort) {
    tests::tools::expectCode([] {(void)write(with(R"("name": {"en": "Projects", "fr": "Projets"},)", ""));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([] {(void)write(with(R"({"en": "Projects", "fr": "Projets"})", R"("  ")"));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([] {(void)write(with(R"({"en": "Projects", "fr": "Projets"})", R"({"english": "x"})"));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([] {(void)write(with(R"({"en": "Projects", "fr": "Projets"})", "\"" + std::string(201, 'x') + "\""));}, ExternalCode::NotebookLimit);
}

TEST(TableCheck, ColumnsAreCheckedOneByOne) {
    tests::tools::expectCode([] {(void)write(with(R"("id": "status")", R"("id": "name")"));}, ExternalCode::NotebookInvalid); // twice
    tests::tools::expectCode([] {(void)write(with(R"("type": "select")", R"("type": "dropdown")"));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([] {(void)write(with(R"("id": "due")", R"("id": "due date")"));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([] {(void)write(with(R"("type": "text"})", R"("type": "number"})"));}, ExternalCode::NotebookTableColumn); // the title column is a text
    tests::tools::expectCode([] {(void)write(with(R"("type": "date"})", R"("type": "date", "options": ["a"]})"));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([] {(void)write(with(R"("type": "relation"})", R"("type": "relation", "target": "bad id"})"));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([] {(void)write(with(R"("type": "text"})", R"("type": "text", "target": "pages"})"));}, ExternalCode::NotebookInvalid);
    EXPECT_NO_THROW((void)write(with(R"("type": "relation"})", R"("type": "relation", "target": "other_table"})")));
    tests::tools::expectCode([] {(void)write(R"({"name": "x", "columns": [], "views": [{"id": "v", "name": "v", "type": "table"}]})");}, ExternalCode::NotebookInvalid);
}

TEST(TableCheck, TooManyColumnsOrViews) {
    std::string columns;
    std::string views;

    for (int i = 0; i < 101; i++) columns += (i == 0 ? "" : ",") + std::string(R"({"id":"c)") + std::to_string(i) + R"(","name":"c","type":"text"})";
    for (int i = 0; i < 51; i++) views += (i == 0 ? "" : ",") + std::string(R"({"id":"v)") + std::to_string(i) + R"(","name":"v","type":"table"})";
    tests::tools::expectCode([&] {(void)write(R"({"name":"x","columns":[)" + columns + R"(],"views":[{"id":"v","name":"v","type":"table"}]})");}, ExternalCode::NotebookLimit);
    tests::tools::expectCode([&] {(void)write(R"({"name":"x","columns":[{"id":"a","name":"a","type":"text"}],"views":[)" + views + "]}");}, ExternalCode::NotebookLimit);
}

TEST(TableCheck, TooManyOptions) {
    std::string options;

    for (int i = 0; i < 501; i++) options += (i == 0 ? "" : ",") + std::string("\"o") + std::to_string(i) + "\"";
    tests::tools::expectCode([&] {(void)write(with(R"("options": [" Idea ", "Done", "Idea"])", "\"options\": [" + options + "]"));}, ExternalCode::NotebookLimit);
}

/* ------------------------------- views ------------------------------- */

TEST(TableCheck, ViewsNameRealColumnsOfTheRightType) {
    tests::tools::expectCode([] {(void)write(with(R"("groupBy": "status")", R"("groupBy": "ghost")"));}, ExternalCode::NotebookTableColumn);
    tests::tools::expectCode([] {(void)write(with(R"("groupBy": "status")", R"("groupBy": "name")"));}, ExternalCode::NotebookTableColumn); // a text cannot group
    tests::tools::expectCode([] {(void)write(with(R"("dateCol": "due")", R"("dateCol": "status")"));}, ExternalCode::NotebookTableColumn);
    tests::tools::expectCode([] {(void)write(with(R"("cover": "files")", R"("cover": "due")"));}, ExternalCode::NotebookTableColumn);
    tests::tools::expectCode([] {(void)write(with(R"("hidden": ["tags"])", R"("hidden": ["name"])"));}, ExternalCode::NotebookTableColumn); // the title column is always shown
    tests::tools::expectCode([] {(void)write(with(R"("hidden": ["tags"])", R"("hidden": ["ghost"])"));}, ExternalCode::NotebookTableColumn);
    tests::tools::expectCode([] {(void)write(with(R"("widths": {"status": 200})", R"("widths": {"status": 10})"));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([] {(void)write(with(R"("sum": {"due": "earliest"})", R"("sum": {"due": "sum"})"));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([] {(void)write(with(R"("type": "kanban")", R"("type": "timeline")"));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([] {(void)write(with(R"("id": "cal")", R"("id": "all")"));}, ExternalCode::NotebookInvalid); // twice
}

TEST(TableCheck, FiltersAndSortsAreCheckedAgainstTheColumn) {
    tests::tools::expectCode([] {(void)write(with(R"("op": "is")", R"("op": "contains")"));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([] {(void)write(with(R"("col": "status", "op")", R"("col": "ghost", "op")"));}, ExternalCode::NotebookTableColumn);
    tests::tools::expectCode([] {(void)write(with(R"("value": "Done")", R"("value": 5)"));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([] {(void)write(with(R"("dir": "asc")", R"("dir": "up")"));}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([] {(void)write(with(R"({"col": "due", "dir": "asc"})", R"({"col": "ghost", "dir": "asc"})"));}, ExternalCode::NotebookTableColumn);
    EXPECT_NO_THROW((void)write(with(R"({"col": "due", "dir": "asc"})", R"({"col": "@updated", "dir": "asc"})")));
}

/* ------------------------------- a write against the stored table ------------------------------- */

TEST(TableCheck, TheSameTableCanBeWrittenAgain) {
    const Table old = parsed();

    EXPECT_NO_THROW((void)write(TABLE, &old));
}

TEST(TableCheck, RemovingAColumnNeedsItsRoute) {
    const Table old = parsed();
    std::string text = TABLE;
    const std::size_t at = text.find(R"(,
    {"id": "done", "name": "Done", "type": "checkbox"})");

    ASSERT_NE(at, std::string::npos);
    text.erase(at, std::string(R"(,
    {"id": "done", "name": "Done", "type": "checkbox"})").size());
    const std::string info = tests::tools::expectCode([&] {(void)write(text, &old);}, ExternalCode::NotebookTableColumn);

    EXPECT_NE(info.find("done"), std::string::npos) << info;
}

TEST(TableCheck, ChangingATypeNeedsItsRoute) {
    const Table old = parsed();

    tests::tools::expectCode([&] {(void)write(with(R"("type": "checkbox")", R"("type": "text")"), &old);}, ExternalCode::NotebookTableColumn);
    tests::tools::expectCode([&] {(void)write(with(R"("type": "relation"})", R"("type": "relation", "target": "other"})"), &old);}, ExternalCode::NotebookTableColumn);
    // a new column and new options are fine
    EXPECT_NO_THROW((void)write(with(R"("options": [" Idea ", "Done", "Idea"])", R"("options": ["Idea", "Wip"])"), &old));
}

TEST(TableCheck, TheTitleColumnStaysFirst) {
    const Table old = parsed();
    std::string text = with(R"({"id": "name", "name": "Name", "type": "text"},)", "");

    text = text.replace(text.find(R"({"id": "status")"), 0, R"({"id": "other", "name": "Other", "type": "text"}, )");
    tests::tools::expectCode([&] {(void)write(text, &old);}, ExternalCode::NotebookTableColumn);
}

/* ------------------------------- rows ------------------------------- */

TEST(TableCheck, RowKeepsOnlyFilledCells) {
    const Table table = parsed();
    const std::string json = TableCheck::row(table, R"({"table": "projects", "cells": {"name": " Hull ", "status": "Done", "due": "", "tags": [], "done": false, "spec": ["home", "home"]}, "extra": 1})");

    EXPECT_EQ(json, R"({"table":"projects","cells":{"name":"Hull","status":"Done","spec":["home"]},"extra":1})");
}

TEST(TableCheck, RowWithoutCells) {
    EXPECT_EQ(TableCheck::row(parsed(), R"({"table": "projects"})"), R"({"table":"projects","cells":{}})");
}

TEST(TableCheck, RowNeedsItsTable) {
    const Table table = parsed();

    tests::tools::expectCode([&] {(void)TableCheck::row(table, R"({"cells": {}})");}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([&] {(void)TableCheck::row(table, R"({"table": "other", "cells": {}})");}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([&] {(void)TableCheck::row(table, R"({"table": 3, "cells": {}})");}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([&] {(void)TableCheck::row(table, R"({"table": "projects", "cells": []})");}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([&] {(void)TableCheck::row(table, "[1]");}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([&] {(void)TableCheck::row(table, "not json");}, ExternalCode::NotebookInvalid);
}

TEST(TableCheck, RowCellsAreCheckedAgainstTheirColumn) {
    const Table table = parsed();

    tests::tools::expectCode([&] {(void)TableCheck::row(table, R"({"table": "projects", "cells": {"ghost": "x"}})");}, ExternalCode::NotebookTableColumn);
    const std::string info = tests::tools::expectCode([&] {(void)TableCheck::row(table, R"({"table": "projects", "cells": {"due": "2026-02-30"}})");}, ExternalCode::NotebookTableCell);

    EXPECT_NE(info.find("due"), std::string::npos) << info;
    tests::tools::expectCode([&] {(void)TableCheck::row(table, R"({"table": "projects", "cells": {"done": "yes"}})");}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([&] {(void)TableCheck::row(table, R"({"table": "projects", "cells": {"name": "a\nb"}})");}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([&] {(void)TableCheck::row(table, R"({"table": "projects", "cells": {"tags": "x"}})");}, ExternalCode::NotebookTableCell);
}

TEST(TableCheck, RowIsLimited) {
    const Table table = parsed();
    std::string many = "[";

    for (int i = 0; i < 200; i++) many += (i == 0 ? "" : ",") + std::string("\"p") + std::to_string(i) + "\"";
    many += "]";
    tests::tools::expectCode([&] {(void)TableCheck::row(table, R"({"table": "projects", "cells": {"spec": )" + many + "}}");}, ExternalCode::NotebookLimit);
    tests::tools::expectCode([&] {(void)TableCheck::row(table, R"({"table": "projects", "cells": {"name": ")" + std::string(300 * 1024, 'x') + R"("}})");}, ExternalCode::NotebookLimit);
    std::string deep = "[";
    for (int i = 0; i < 40; i++) deep += "[";
    tests::tools::expectCode([&] {(void)TableCheck::row(table, R"({"table": "projects", "cells": {"x": )" + deep + "}}");}, ExternalCode::NotebookLimit);
}

TEST(TableCheck, StoredRowsAreReadLeniently) {
    const Table table = parsed();
    xnote::storage::Record record;

    record.id = "projects.r1";
    record.data = R"({"table":"projects","cells":{"name":"Hull","ghost":"x","due":"2026-12-04","tags":7}})"; // a removed column, a wrong shape
    const xnote::notebook::tables::Row row = TableCheck::readRow(table, record);

    EXPECT_EQ(row.cells.size(), 2u);
    EXPECT_EQ(TableCheck::title(table, row, "en"), "Hull");
}

TEST(TableCheck, Ids) {
    EXPECT_TRUE(TableCheck::isTableId("projects_2-b"));
    EXPECT_FALSE(TableCheck::isTableId("a.b"));
    EXPECT_FALSE(TableCheck::isTableId(""));
    EXPECT_FALSE(TableCheck::isTableId(std::string(65, 'a')));
    EXPECT_TRUE(TableCheck::isRowPart(std::string(63, 'a')));
    EXPECT_FALSE(TableCheck::isRowPart(std::string(64, 'a')));
    EXPECT_EQ(TableCheck::tableOf("projects.r1"), "projects");
    EXPECT_EQ(TableCheck::tableOf("nodot"), "");
}
