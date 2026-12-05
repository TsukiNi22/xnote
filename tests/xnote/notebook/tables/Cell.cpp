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
##  @file Cell.cpp

File Description:
##  Unit tests of the cell values of the tables: text, checks per column type, conversions
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/tables/Cell.hpp"
#include "tools/ExpectCode.hpp"
#include <gtest/gtest.h>
#include <memory>
#include <yyjson.h>
#include <optional>
#include <string>
#include <vector>
#include <map>

using xnote::notebook::tables::Cell;
using xnote::notebook::tables::Column;
using xnote::notebook::tables::ColumnType;
using xnote::notebook::tables::Value;
using utils::exception::ExternalCode;

namespace {

Column column(const ColumnType type, const std::string& id = "c")
{
    Column out;

    out.id = id;
    out.type = type;
    return out;
}

Value text(const std::string& text)
{
    Value out;

    out.kind = Value::Kind::Text;
    out.text = text;
    return out;
}

Value number(const double number)
{
    Value out;

    out.kind = Value::Kind::Number;
    out.number = number;
    return out;
}

Value flag(const bool flag)
{
    Value out;

    out.kind = Value::Kind::Bool;
    out.flag = flag;
    return out;
}

Value list(const std::vector<std::string>& items)
{
    Value out;

    out.kind = Value::Kind::List;
    out.list = items;
    return out;
}

Value lang(const std::map<std::string, std::string>& texts)
{
    Value out;

    out.kind = Value::Kind::Lang;
    out.langs = texts;
    return out;
}

// A value read from JSON text
Value read(const std::string& json)
{
    std::unique_ptr<yyjson_doc, void (*)(yyjson_doc*)> doc(yyjson_read(json.data(), json.size(), YYJSON_READ_NOFLAG), yyjson_doc_free); // freed when the read throws too

    return Cell::read(yyjson_doc_get_root(doc.get()), "c");
}

Value check(const ColumnType type, const Value& value, const bool title = false)
{
    return Cell::check(column(type), value, title);
}

}

/* ------------------------------- types ------------------------------- */

TEST(Cell, TypeNamesRoundTrip) {
    for (const char* name: {"text", "number", "select", "multiselect", "person", "date", "checkbox", "rating", "url", "relation", "file"}) {
        ASSERT_TRUE(Cell::typeOf(name).has_value()) << name;
        EXPECT_EQ(Cell::typeName(*Cell::typeOf(name)), name);
    }
    EXPECT_FALSE(Cell::typeOf("table").has_value());
    EXPECT_FALSE(Cell::typeOf("").has_value());
}

TEST(Cell, OperatorsFollowTheType) {
    EXPECT_TRUE(Cell::allows(ColumnType::Text, "contains"));
    EXPECT_FALSE(Cell::allows(ColumnType::Text, "gt"));
    EXPECT_TRUE(Cell::allows(ColumnType::Number, "gte"));
    EXPECT_TRUE(Cell::allows(ColumnType::Multiselect, "has"));
    EXPECT_FALSE(Cell::allows(ColumnType::Multiselect, "is"));
    EXPECT_TRUE(Cell::allows(ColumnType::Checkbox, "is"));
    EXPECT_FALSE(Cell::allows(ColumnType::Checkbox, "empty"));
    EXPECT_FALSE(Cell::allows(ColumnType::Rating, "empty"));
    EXPECT_TRUE(Cell::allows(ColumnType::Date, "before"));
    EXPECT_TRUE(Cell::canGroup(ColumnType::Select));
    EXPECT_TRUE(Cell::canGroup(ColumnType::Rating));
    EXPECT_FALSE(Cell::canGroup(ColumnType::Text));
    EXPECT_TRUE(Cell::allowsSummary(ColumnType::Number, "sum"));
    EXPECT_FALSE(Cell::allowsSummary(ColumnType::Text, "sum"));
    EXPECT_TRUE(Cell::allowsSummary(ColumnType::Text, "none"));
}

/* ------------------------------- text ------------------------------- */

TEST(Cell, FoldRemovesMarksCaseAndSpaces) {
    EXPECT_EQ(Cell::fold("  Éléphant   ROSE "), "elephant rose");
    EXPECT_EQ(Cell::fold("Ça va, Noël à Zürich"), "ca va, noel a zurich");
    EXPECT_EQ(Cell::fold("Œuvre"), "oeuvre");
    EXPECT_EQ(Cell::fold("Łódź"), "lodz");
    EXPECT_EQ(Cell::fold("e\xCC\x81"), "e"); // e + combining acute
    EXPECT_EQ(Cell::fold(""), "");
}

TEST(Cell, QuoteEscapes) {
    EXPECT_EQ(Cell::quote("a\"b\\c\n\t"), "\"a\\\"b\\\\c\\n\\t\"");
    EXPECT_EQ(Cell::quote(std::string("\x01", 1)), "\"\\u0001\"");
    EXPECT_EQ(Cell::quote("é"), "\"é\"");
}

TEST(Cell, NumbersAreShort) {
    EXPECT_EQ(Cell::number(5), "5");
    EXPECT_EQ(Cell::number(-12), "-12");
    EXPECT_EQ(Cell::number(2.5), "2.5");
    EXPECT_EQ(Cell::number(0), "0");
}

TEST(Cell, DaysAreRealDays) {
    EXPECT_TRUE(Cell::isDay("2026-12-04"));
    EXPECT_TRUE(Cell::isDay("2024-02-29"));
    EXPECT_FALSE(Cell::isDay("2026-02-29"));
    EXPECT_FALSE(Cell::isDay("2026-02-30"));
    EXPECT_FALSE(Cell::isDay("2026-13-01"));
    EXPECT_FALSE(Cell::isDay("2026-4-1"));
    EXPECT_FALSE(Cell::isDay("2026-12-04T10:00"));
    EXPECT_TRUE(Cell::isDay(Cell::today()));
}

/* ------------------------------- read and write ------------------------------- */

TEST(Cell, ReadKeepsTheShape) {
    EXPECT_EQ(read("null").kind, Value::Kind::Empty);
    EXPECT_EQ(read("true").kind, Value::Kind::Bool);
    EXPECT_EQ(read("4.5").number, 4.5);
    EXPECT_EQ(read("\"x\"").text, "x");
    EXPECT_EQ(read("[\"a\",\"b\"]").list.size(), 2u);
    EXPECT_EQ(read("{\"en\":\"x\",\"fr\":\"y\"}").langs.size(), 2u);
    tests::tools::expectCode([] {(void)read("[1]");}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)read("{\"en\":1}");}, ExternalCode::NotebookTableCell);
}

TEST(Cell, JsonRoundTrips) {
    EXPECT_EQ(Cell::json(text("a\"b")), "\"a\\\"b\"");
    EXPECT_EQ(Cell::json(number(3)), "3");
    EXPECT_EQ(Cell::json(flag(true)), "true");
    EXPECT_EQ(Cell::json(list({"a", "b"})), "[\"a\",\"b\"]");
    EXPECT_EQ(Cell::json(lang({{"en", "x"}, {"fr", "y"}})), "{\"en\":\"x\",\"fr\":\"y\"}");
    EXPECT_EQ(Cell::json(Value()), "null");
}

/* ------------------------------- check ------------------------------- */

TEST(Cell, EmptyStaysEmptyForEveryType) {
    for (const ColumnType type: {ColumnType::Text, ColumnType::Number, ColumnType::Select, ColumnType::Multiselect, ColumnType::Person, ColumnType::Date, ColumnType::Checkbox, ColumnType::Rating, ColumnType::Url, ColumnType::Relation, ColumnType::File})
        EXPECT_TRUE(Cell::isEmpty(check(type, Value())));
}

TEST(Cell, TextIsTrimmedAndLimited) {
    EXPECT_EQ(check(ColumnType::Text, text("  hello \n")).text, "hello");
    EXPECT_TRUE(Cell::isEmpty(check(ColumnType::Text, text("   "))));
    EXPECT_EQ(check(ColumnType::Text, text("two\nlines")).text, "two\nlines");
    tests::tools::expectCode([] {(void)check(ColumnType::Text, text(std::string("bell\x07", 5)));}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::Text, number(1));}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::Text, text(std::string(16 * 1024 + 1, 'x')));}, ExternalCode::NotebookLimit);
    EXPECT_EQ(check(ColumnType::Text, text(std::string(16 * 1024, 'x'))).text.size(), 16u * 1024u);
}

TEST(Cell, TitleIsOneLine) {
    EXPECT_EQ(check(ColumnType::Text, text(" Title "), true).text, "Title");
    tests::tools::expectCode([] {(void)check(ColumnType::Text, text("two\nlines"), true);}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::Text, text(std::string(1025, 'x')), true);}, ExternalCode::NotebookLimit);
}

TEST(Cell, TextByLanguage) {
    const Value kept = check(ColumnType::Text, lang({{"en", " Hello "}, {"fr", ""}, {"de", "Hallo"}}));

    EXPECT_EQ(kept.kind, Value::Kind::Lang);
    EXPECT_EQ(kept.langs.size(), 2u);
    EXPECT_EQ(kept.langs.at("en"), "Hello");
    EXPECT_TRUE(Cell::isEmpty(check(ColumnType::Text, lang({{"en", " "}}))));
    tests::tools::expectCode([] {(void)check(ColumnType::Text, lang({{"English", "x"}}));}, ExternalCode::NotebookTableCell);
}

TEST(Cell, NumberIsANumber) {
    EXPECT_EQ(check(ColumnType::Number, number(12.5)).number, 12.5);
    EXPECT_EQ(check(ColumnType::Number, number(0)).kind, Value::Kind::Number); // 0 is a value, not empty
    tests::tools::expectCode([] {(void)check(ColumnType::Number, text("12"));}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::Number, flag(true));}, ExternalCode::NotebookTableCell);
}

TEST(Cell, ChoicesAreShortOneLineTexts) {
    EXPECT_EQ(check(ColumnType::Select, text(" Done ")).text, "Done");
    EXPECT_TRUE(Cell::isEmpty(check(ColumnType::Select, text(" "))));
    tests::tools::expectCode([] {(void)check(ColumnType::Select, text("a\nb"));}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::Select, text(std::string(201, 'x')));}, ExternalCode::NotebookLimit);
    tests::tools::expectCode([] {(void)check(ColumnType::Select, list({"a"}));}, ExternalCode::NotebookTableCell);
    EXPECT_EQ(check(ColumnType::Person, text("Ada example")).text, "Ada example");
    tests::tools::expectCode([] {(void)check(ColumnType::Person, text(std::string(81, 'x')));}, ExternalCode::NotebookLimit);
}

TEST(Cell, MultiselectDropsEmptyAndDoubles) {
    const Value kept = check(ColumnType::Multiselect, list({" a ", "b", "a", ""}));

    EXPECT_EQ(kept.list, (std::vector<std::string>{"a", "b"}));
    EXPECT_TRUE(Cell::isEmpty(check(ColumnType::Multiselect, list({}))));
    EXPECT_TRUE(Cell::isEmpty(check(ColumnType::Multiselect, list({" "}))));
    tests::tools::expectCode([] {(void)check(ColumnType::Multiselect, text("a"));}, ExternalCode::NotebookTableCell);
    std::vector<std::string> many;
    for (int i = 0; i < 101; i++) many.push_back("v" + std::to_string(i));
    tests::tools::expectCode([&] {(void)check(ColumnType::Multiselect, list(many));}, ExternalCode::NotebookLimit);
}

TEST(Cell, DateIsARealDay) {
    EXPECT_EQ(check(ColumnType::Date, text("2026-12-04")).text, "2026-12-04");
    EXPECT_TRUE(Cell::isEmpty(check(ColumnType::Date, text(""))));
    tests::tools::expectCode([] {(void)check(ColumnType::Date, text("2026-02-30"));}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::Date, text("4 December"));}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::Date, number(20261204));}, ExternalCode::NotebookTableCell);
}

TEST(Cell, CheckboxFalseIsEmpty) {
    EXPECT_TRUE(check(ColumnType::Checkbox, flag(true)).flag);
    EXPECT_TRUE(Cell::isEmpty(check(ColumnType::Checkbox, flag(false))));
    tests::tools::expectCode([] {(void)check(ColumnType::Checkbox, text("true"));}, ExternalCode::NotebookTableCell);
}

TEST(Cell, RatingIsAWholeNumberFromZeroToFive) {
    EXPECT_EQ(check(ColumnType::Rating, number(4)).number, 4);
    EXPECT_TRUE(Cell::isEmpty(check(ColumnType::Rating, number(0))));
    tests::tools::expectCode([] {(void)check(ColumnType::Rating, number(6));}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::Rating, number(-1));}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::Rating, number(2.5));}, ExternalCode::NotebookTableCell);
}

TEST(Cell, UrlIsHttpWithoutSpace) {
    EXPECT_EQ(check(ColumnType::Url, text(" https://wiki.example/x ")).text, "https://wiki.example/x");
    EXPECT_TRUE(Cell::isEmpty(check(ColumnType::Url, text(""))));
    tests::tools::expectCode([] {(void)check(ColumnType::Url, text("ftp://files.example/x"));}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::Url, text("https://a.example/b c"));}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::Url, text("javascript:alert(1)"));}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::Url, text("https://a.example/" + std::string(2100, 'x')));}, ExternalCode::NotebookTableCell);
}

TEST(Cell, RelationsAreRecordIds) {
    EXPECT_EQ(check(ColumnType::Relation, list({"home", "a.b", "home"})).list, (std::vector<std::string>{"home", "a.b"}));
    tests::tools::expectCode([] {(void)check(ColumnType::Relation, list({"a/b"}));}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::Relation, list({".hidden"}));}, ExternalCode::NotebookTableCell);
    tests::tools::expectCode([] {(void)check(ColumnType::File, list({""}));}, ExternalCode::NotebookTableCell);
    Column toTable = column(ColumnType::Relation);

    toTable.target = "projects";
    EXPECT_EQ(Cell::check(toTable, list({"projects.r1"}), false).list.size(), 1u);
    tests::tools::expectCode([&] {(void)Cell::check(toTable, list({"other.r1"}), false);}, ExternalCode::NotebookTableCell);
}

/* ------------------------------- text and convert ------------------------------- */

TEST(Cell, TextShowsLabelsAndLanguages) {
    const xnote::notebook::tables::Labels labels = [](const Column&, const std::string& id) {return "Label " + id;};

    EXPECT_EQ(Cell::text(column(ColumnType::Relation), list({"a", "b"}), "en", labels), "Label a, Label b");
    EXPECT_EQ(Cell::text(column(ColumnType::Multiselect), list({"a", "b"}), "en", labels), "a, b");
    EXPECT_EQ(Cell::text(column(ColumnType::Text), lang({{"en", "x"}, {"fr", "y"}}), "fr", nullptr), "y");
    EXPECT_EQ(Cell::text(column(ColumnType::Text), lang({{"de", "z"}}), "fr", nullptr), "z"); // the first one
    EXPECT_EQ(Cell::text(column(ColumnType::Number), number(7), "en", nullptr), "7");
    EXPECT_EQ(Cell::text(column(ColumnType::Checkbox), flag(true), "en", nullptr), "true");
}

namespace {

Value convert(const ColumnType from, const Value& value, const ColumnType to, bool& lost)
{
    return Cell::convert(column(from), value, column(to), "en", nullptr, nullptr, lost);
}

}

TEST(Cell, ConvertToText) {
    bool lost = true;

    EXPECT_EQ(convert(ColumnType::Number, number(12), ColumnType::Text, lost).text, "12");
    EXPECT_FALSE(lost);
    EXPECT_EQ(convert(ColumnType::Multiselect, list({"a", "b"}), ColumnType::Text, lost).text, "a, b");
    EXPECT_EQ(convert(ColumnType::Checkbox, flag(true), ColumnType::Text, lost).text, "true");
    EXPECT_EQ(convert(ColumnType::Text, lang({{"en", "x"}}), ColumnType::Text, lost).kind, Value::Kind::Lang); // stays as it is
}

TEST(Cell, ConvertToNumberAndRating) {
    bool lost = false;

    EXPECT_EQ(convert(ColumnType::Text, text("12,5"), ColumnType::Number, lost).number, 12.5);
    EXPECT_FALSE(lost);
    EXPECT_TRUE(Cell::isEmpty(convert(ColumnType::Text, text("twelve"), ColumnType::Number, lost)));
    EXPECT_TRUE(lost);
    EXPECT_EQ(convert(ColumnType::Checkbox, flag(true), ColumnType::Number, lost).number, 1);
    EXPECT_EQ(convert(ColumnType::Number, number(4), ColumnType::Rating, lost).number, 4);
    EXPECT_FALSE(lost);
    EXPECT_TRUE(Cell::isEmpty(convert(ColumnType::Number, number(9), ColumnType::Rating, lost)));
    EXPECT_TRUE(lost);
    EXPECT_TRUE(Cell::isEmpty(convert(ColumnType::Number, number(2.5), ColumnType::Rating, lost)));
    EXPECT_TRUE(lost);
}

TEST(Cell, ConvertToDateAndUrl) {
    bool lost = false;

    EXPECT_EQ(convert(ColumnType::Text, text("2026-12-04"), ColumnType::Date, lost).text, "2026-12-04");
    EXPECT_FALSE(lost);
    EXPECT_EQ(convert(ColumnType::Text, text("2026-12-04T10:30:00Z"), ColumnType::Date, lost).text, "2026-12-04");
    EXPECT_FALSE(lost);
    EXPECT_TRUE(Cell::isEmpty(convert(ColumnType::Text, text("yesterday"), ColumnType::Date, lost)));
    EXPECT_TRUE(lost);
    EXPECT_EQ(convert(ColumnType::Text, text("https://wiki.example/a"), ColumnType::Url, lost).text, "https://wiki.example/a");
    EXPECT_FALSE(lost);
    EXPECT_TRUE(Cell::isEmpty(convert(ColumnType::Text, text("wiki.example"), ColumnType::Url, lost)));
    EXPECT_TRUE(lost);
}

TEST(Cell, ConvertToCheckbox) {
    bool lost = false;

    EXPECT_TRUE(convert(ColumnType::Text, text("yes"), ColumnType::Checkbox, lost).flag);
    EXPECT_TRUE(Cell::isEmpty(convert(ColumnType::Text, text("Non"), ColumnType::Checkbox, lost)));
    EXPECT_TRUE(Cell::isEmpty(convert(ColumnType::Text, text("0"), ColumnType::Checkbox, lost)));
    EXPECT_TRUE(Cell::isEmpty(convert(ColumnType::Text, text("OFF"), ColumnType::Checkbox, lost)));
    EXPECT_TRUE(convert(ColumnType::Number, number(3), ColumnType::Checkbox, lost).flag);
}

TEST(Cell, ConvertToChoices) {
    bool lost = false;

    EXPECT_EQ(convert(ColumnType::Text, text("Done"), ColumnType::Select, lost).text, "Done");
    EXPECT_FALSE(lost);
    EXPECT_EQ(convert(ColumnType::Multiselect, list({"a", "b"}), ColumnType::Select, lost).text, "a"); // the others are lost
    EXPECT_TRUE(lost);
    EXPECT_EQ(convert(ColumnType::Text, text("a, b, a, "), ColumnType::Multiselect, lost).list, (std::vector<std::string>{"a", "b"}));
    EXPECT_FALSE(lost);
    EXPECT_EQ(convert(ColumnType::Select, text("Done"), ColumnType::Multiselect, lost).list, (std::vector<std::string>{"Done"}));
    EXPECT_EQ(convert(ColumnType::Number, number(5), ColumnType::Person, lost).text, "5");
}

TEST(Cell, ConvertToRelationsResolvesTexts) {
    bool lost = false;
    const xnote::notebook::tables::Resolver resolver = [](const Column&, const std::string& text) -> std::optional<std::string> {
        if (text == "Home" || text == "home") return "home";
        if (text == "About") return "about";
        return std::nullopt;
    };
    const Value out = Cell::convert(column(ColumnType::Text), text("Home, About, Nowhere"), column(ColumnType::Relation), "en", nullptr, resolver, lost);

    EXPECT_EQ(out.list, (std::vector<std::string>{"home", "about"}));
    EXPECT_TRUE(lost);
    EXPECT_FALSE(Cell::convert(column(ColumnType::Text), text("home"), column(ColumnType::File), "en", nullptr, resolver, lost).list.empty());
    EXPECT_TRUE(Cell::isEmpty(Cell::convert(column(ColumnType::Text), text("Nowhere"), column(ColumnType::Relation), "en", nullptr, resolver, lost)));
    EXPECT_TRUE(lost);
}

TEST(Cell, ConvertFromRelationUsesLabels) {
    bool lost = false;
    const xnote::notebook::tables::Labels labels = [](const Column&, const std::string& id) {return "Page " + id;};
    const Value out = Cell::convert(column(ColumnType::Relation), list({"a", "b"}), column(ColumnType::Text), "en", labels, nullptr, lost);

    EXPECT_EQ(out.text, "Page a, Page b");
    EXPECT_FALSE(lost);
}

TEST(Cell, EmptyConvertsToEmptyWithoutLoss) {
    bool lost = true;

    EXPECT_TRUE(Cell::isEmpty(convert(ColumnType::Text, Value(), ColumnType::Number, lost)));
    EXPECT_FALSE(lost);
}
