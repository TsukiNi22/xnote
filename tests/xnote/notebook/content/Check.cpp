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
##  @file Check.cpp

File Description:
##  Unit tests of the validation of the records of the Notebook
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/content/Check.hpp"
#include "tools/ExpectCode.hpp"
#include <gtest/gtest.h>
#include <functional>
#include <yyjson.h>
#include <string>

using xnote::notebook::Check;
using utils::exception::ExternalCode;

namespace {

const xnote::storage::Author writer = Check::author("Ines Calder", false);

std::string page(const std::string& json) {return Check::page(json, writer);}

// A string member of a JSON text ("" when missing)
std::string field(const std::string& json, const char* key)
{
    yyjson_doc* doc = yyjson_read(json.data(), json.size(), YYJSON_READ_NOFLAG);
    yyjson_val* value = yyjson_obj_get(yyjson_doc_get_root(doc), key);
    const std::string out = yyjson_is_str(value) ? yyjson_get_str(value) : "";

    yyjson_doc_free(doc);
    return out;
}

bool has(const std::string& json, const char* key)
{
    yyjson_doc* doc = yyjson_read(json.data(), json.size(), YYJSON_READ_NOFLAG);
    const bool found = yyjson_obj_get(yyjson_doc_get_root(doc), key) != nullptr;

    yyjson_doc_free(doc);
    return found;
}

void invalid(const std::string& json) {tests::tools::expectCode([&] {(void)page(json);}, ExternalCode::NotebookInvalid);}

} // namespace

/* ------------------------------- values ------------------------------- */

TEST(Check, NameIsCleaned) {
    EXPECT_EQ(Check::name("  Ines \t Calder\n"), "Ines Calder");
    EXPECT_EQ(Check::name("a\x01" "b"), "a b");
    EXPECT_EQ(Check::name(""), "");
    EXPECT_EQ(Check::name(std::string(200, 'x')).size(), 80u);
}

TEST(Check, NameIsCutOnACharacterBoundary) {
    std::string name;

    for (int i = 0; i < 100; i++) name += "é"; // 2 bytes each
    const std::string cut = Check::name(name);
    EXPECT_LE(cut.size(), 80u);
    EXPECT_EQ(cut.size() % 2, 0u);
}

TEST(Check, AuthorDefaultsToUser) {
    EXPECT_EQ(Check::author("", false).name, "user");
    EXPECT_EQ(Check::author(" \n", true).name, "user");
    EXPECT_TRUE(Check::author("claude", true).ai);
    EXPECT_EQ(Check::author(" claude ", true).name, "claude");
}

TEST(Check, DateAndLanguage) {
    EXPECT_TRUE(Check::isDate("2026-12-04"));
    EXPECT_FALSE(Check::isDate("2026-13-04"));
    EXPECT_FALSE(Check::isDate("2026-12-00"));
    EXPECT_FALSE(Check::isDate("2026-12-32"));
    EXPECT_FALSE(Check::isDate("26-12-04"));
    EXPECT_FALSE(Check::isDate("2026/12/04"));
    EXPECT_TRUE(Check::isLang("en"));
    EXPECT_TRUE(Check::isLang("fil"));
    EXPECT_FALSE(Check::isLang("EN"));
    EXPECT_FALSE(Check::isLang("e"));
    EXPECT_FALSE(Check::isLang("engl"));
}

/* ------------------------------- pages ------------------------------- */

TEST(Check, PageDefaults) {
    const std::string out = page(R"({"title":"  Home  "})");

    EXPECT_EQ(field(out, "title"), "Home");
    EXPECT_EQ(field(out, "lang"), "en");
    EXPECT_EQ(field(out, "body"), "");
    EXPECT_NE(out.find("\"authors\":[\"Ines Calder\"]"), std::string::npos); // the writer, when the page has none
}

TEST(Check, PageKeepsUnknownFields) {
    const std::string out = page(R"({"title":"T","custom":{"a":[1,2]},"pinned":true})");

    EXPECT_NE(out.find("\"custom\":{\"a\":[1,2]}"), std::string::npos);
    EXPECT_NE(out.find("\"pinned\":true"), std::string::npos);
}

TEST(Check, PageTagsAreCleaned) {
    const std::string out = page(R"({"title":"T","tags":[" #a ","a","b","",  "##c"]})");

    EXPECT_NE(out.find("\"tags\":[\"a\",\"b\",\"c\"]"), std::string::npos);
}

TEST(Check, PageAuthorsAreCleanedAndKept) {
    const std::string out = page(R"({"title":"T","authors":[" Tomas  Brekke ","Tomas Brekke","claude"]})");

    EXPECT_NE(out.find("\"authors\":[\"Tomas Brekke\",\"claude\"]"), std::string::npos);
}

TEST(Check, PageTranslations) {
    const std::string out = page(R"({"title":"Home","lang":"en","tr":{"fr":{"title":"Accueil","body":"Bonjour"},"de":{"title":"Start","body":"  "},"en":{"title":"x","body":"y"}}})");

    EXPECT_NE(out.find("\"fr\":{\"title\":\"Accueil\",\"body\":\"Bonjour\"}"), std::string::npos);
    EXPECT_EQ(out.find("\"de\""), std::string::npos); // empty body: no translation
    EXPECT_EQ(out.find("\"en\":{"), std::string::npos) << out; // the source language is not a translation
}

TEST(Check, PageWithoutTranslationDropsTr) {
    EXPECT_FALSE(has(page(R"({"title":"T","tr":{}})"), "tr"));
    EXPECT_FALSE(has(page(R"({"title":"T","tr":null})"), "tr"));
}

TEST(Check, PageRefusals) {
    invalid("{");
    invalid("[]");
    invalid("{}");
    invalid(R"({"title":"   "})");
    invalid(R"({"title":3})");
    invalid(R"({"title":"a\nb"})");
    invalid(R"({"title":"T","body":4})");
    invalid(R"({"title":"T","tags":"a"})");
    invalid(R"({"title":"T","tags":[1]})");
    invalid(R"({"title":"T","pinned":"yes"})");
    invalid(R"({"title":"T","created":"yesterday"})");
    invalid(R"({"title":"T","lang":"EN"})");
    invalid(R"({"title":"T","tr":{"FR":{"body":"x"}}})");
    invalid(R"({"title":"T","tr":{"fr":"x"}})");
    invalid(R"({"title":"T","authors":[3]})");
}

TEST(Check, MessageNamesTheField) {
    const std::string message = tests::tools::expectCode([] {(void)page(R"({"title":"T","pinned":1})");}, ExternalCode::NotebookInvalid);

    EXPECT_NE(message.find("pinned"), std::string::npos);
}

TEST(Check, PageLimits) {
    const std::function<void(const std::string&)> limit = [](const std::string& json) {tests::tools::expectCode([&] {(void)page(json);}, ExternalCode::NotebookLimit);};

    limit(R"({"title":")" + std::string(201, 'a') + R"("})");
    limit(R"({"title":"T","folder":")" + std::string(101, 'a') + R"("})");
    limit(R"({"title":"T","body":")" + std::string((1u << 20) + 1, 'a') + R"("})");
    limit(R"({"title":"T","pad":")" + std::string((4u << 20) + 1, 'a') + R"("})");
    std::string tags = R"({"title":"T","tags":[)";
    for (int i = 0; i < 70; i++) tags += (i ? ",\"t" : "\"t") + std::to_string(i) + "\"";
    limit(tags + "]}");
    limit(R"({"title":"T","tags":[")" + std::string(65, 'a') + R"("]})");
}

TEST(Check, PageDepthIsLimited) {
    const std::string deep = R"({"title":"T","x":)" + std::string(40, '[') + std::string(40, ']') + "}";

    tests::tools::expectCode([&] {(void)page(deep);}, ExternalCode::NotebookLimit);
    const std::string fine = R"({"title":"T","x":)" + std::string(20, '[') + std::string(20, ']') + "}";
    EXPECT_NO_THROW((void)page(fine));
    EXPECT_NO_THROW((void)page(R"({"title":"T","body":"[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[["})")); // brackets inside a text do not count
}

TEST(Check, PageTranslationLimit) {
    std::string json = R"({"title":"T","tr":{)";

    for (char a = 'a'; a < 'a' + 17; a++) json += std::string(a == 'a' ? "" : ",") + "\"x" + a + "\":{\"body\":\"b\"}";
    json += "}}";
    tests::tools::expectCode([&] {(void)page(json);}, ExternalCode::NotebookLimit);
}

/* ------------------------------- other kinds ------------------------------- */

TEST(Check, UnknownKind) {
    tests::tools::expectCode([] {(void)Check::normalize("entities", "{}", writer);}, ExternalCode::NotebookUnknownKind);
}

TEST(Check, Journal) {
    const std::string out = Check::normalize("journal", R"({"date":"2026-12-02","mood":4,"body":"x","tasks":["tk1"]})", writer);

    EXPECT_EQ(field(out, "date"), "2026-12-02");
    EXPECT_TRUE(has(out, "tasks"));
    const std::function<void(const std::string&)> bad = [](const std::string& json) {tests::tools::expectCode([&] {(void)Check::journal(json);}, ExternalCode::NotebookInvalid);};
    bad("{}");
    bad(R"({"date":"2026-02-xx"})");
    bad(R"({"date":"2026-12-02","mood":6})");
    bad(R"({"date":"2026-12-02","mood":"4"})");
    tests::tools::expectCode([] {(void)Check::journal(R"({"date":"2026-12-02","body":")" + std::string((256u << 10) + 1, 'a') + R"("})");}, ExternalCode::NotebookLimit);
}

TEST(Check, Task) {
    EXPECT_NO_THROW((void)Check::task(R"({"title":"Do it","due":null,"priority":2,"done":false,"page":"Home"})"));
    EXPECT_NO_THROW((void)Check::task(R"({"title":"Do it","due":"2026-12-24"})"));
    const std::function<void(const std::string&)> bad = [](const std::string& json) {tests::tools::expectCode([&] {(void)Check::task(json);}, ExternalCode::NotebookInvalid);};
    bad("{}");
    bad(R"({"title":"T","priority":0})");
    bad(R"({"title":"T","priority":4})");
    bad(R"({"title":"T","priority":1.5})");
    bad(R"({"title":"T","done":"no"})");
    bad(R"({"title":"T","due":"soon"})");
    bad(R"({"title":"T","page":5})");
}

TEST(Check, Calendar) {
    const std::string out = Check::normalize("calendar", R"({"title":" Visit ","date":"2026-12-02","time":"10:30","end":"2026-12-03","note":"n"})", writer);

    EXPECT_EQ(field(out, "title"), "Visit");
    EXPECT_EQ(field(out, "note"), "n");
    const std::function<void(const std::string&)> bad = [](const std::string& json) {tests::tools::expectCode([&] {(void)Check::calendar(json);}, ExternalCode::NotebookInvalid);};
    bad(R"({"date":"2026-12-02"})");
    bad(R"({"title":"T"})");
    bad(R"({"title":"T","date":"tomorrow"})");
    bad(R"({"title":"T","date":"2026-12-02","end":"x"})");
}

TEST(Check, OtherKindsNeedAnObjectWithinLimits) {
    EXPECT_NO_THROW((void)Check::normalize("tables", R"({"a":1})", writer));
    tests::tools::expectCode([&] {(void)Check::normalize("tables", "[1]", writer);}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([&] {(void)Check::normalize("tables", "nope", writer);}, ExternalCode::NotebookInvalid);
}

TEST(Check, MediaGoesThroughItsOwnValidator) {
    EXPECT_NO_THROW((void)Check::normalize("media", R"({"blob":"00000000000000000000000000000001","type":"image","title":"A photo"})", writer));
    tests::tools::expectCode([&] {(void)Check::normalize("media", R"({"a":1})", writer);}, ExternalCode::NotebookInvalid);
    tests::tools::expectCode([&] {(void)Check::normalize("media", "[1]", writer);}, ExternalCode::NotebookInvalid);
}
