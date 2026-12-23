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
##  @file Json.cpp

File Description:
##  Unit tests of the JSON helper: limits of the parser, access to the members, patch, wire envelopes
\**************************************************************/

#include "xnote/api/Support.hpp"
#include "xnote/api/wire/Json.hpp"
#include <gtest/gtest.h>
#include <string>

using tests::api::expectCode;
using Code = utils::exception::ExternalCode;

/* ------------------------------- Json ------------------------------- */

TEST(Json, ParsesAnObject) {
    const xnote::api::Json json = xnote::api::Json::parse(R"({"a":"x","n":12,"o":{"k":1},"z":null})");

    EXPECT_TRUE(json.isObject());
    EXPECT_TRUE(json.isObject("o"));
    EXPECT_FALSE(json.isObject("a"));
    EXPECT_TRUE(json.has("z"));
    EXPECT_FALSE(json.has("missing"));
    EXPECT_EQ(json.getString("a").value_or(""), "x");
    EXPECT_FALSE(json.getString("n").has_value());
    EXPECT_EQ(json.getInt("n").value_or(0), 12);
    EXPECT_FALSE(json.getInt("a").has_value());
    EXPECT_EQ(json.getRaw("o").value_or(""), R"({"k":1})");
}

TEST(Json, RootThatIsNotAnObject) {
    EXPECT_FALSE(xnote::api::Json::parse("[1,2]").isObject());
    EXPECT_FALSE(xnote::api::Json::parse("12").isObject());
}

TEST(Json, InvalidTextIsABadRequest) {
    expectCode([] {(void)xnote::api::Json::parse("{");}, Code::ApiBadRequest);
    expectCode([] {(void)xnote::api::Json::parse("");}, Code::ApiBadRequest);
    expectCode([] {(void)xnote::api::Json::parse("{\"a\":1} trailing");}, Code::ApiBadRequest);
}

TEST(Json, TooLargeText) {
    expectCode([] {(void)xnote::api::Json::parse(std::string(100, ' ') + "{}", 50);}, Code::ServerPayloadTooLarge);
}

TEST(Json, TooDeep) {
    const std::string deep = std::string(100, '[') + std::string(100, ']');

    expectCode([&] {(void)xnote::api::Json::parse(deep);}, Code::ApiBadRequest);
    EXPECT_NO_THROW((void)xnote::api::Json::parse(std::string(60, '[') + std::string(60, ']')));
}

TEST(Json, BracketsInStringsAreNotDepth) {
    EXPECT_NO_THROW((void)xnote::api::Json::parse("{\"a\":\"" + std::string(500, '[') + "\"}"));
}

TEST(Json, EscapeQuotesAndControls) {
    EXPECT_EQ(xnote::api::Json::escape("a\"b\\c\n"), R"("a\"b\\c\n")");
    EXPECT_EQ(xnote::api::Json::escape(""), "\"\"");
}

TEST(Json, PickKeepsTheGivenMembers) {
    EXPECT_EQ(xnote::api::Json::pick(R"({"a":1,"b":2,"c":3})", {"c", "a"}), R"({"c":3,"a":1})"); // the order of the keys given
    EXPECT_EQ(xnote::api::Json::pick(R"({"a":1})", {"z"}), "{}");
}

TEST(Json, MergePatchRfc7386) {
    EXPECT_EQ(xnote::api::Json::mergePatch(R"({"a":1,"b":2})", R"({"b":null,"c":3})"), R"({"a":1,"c":3})");
    EXPECT_EQ(xnote::api::Json::mergePatch(R"({"a":{"x":1,"y":2}})", R"({"a":{"y":5}})"), R"({"a":{"x":1,"y":5}})");
    EXPECT_EQ(xnote::api::Json::mergePatch(R"({"a":[1,2]})", R"({"a":[3]})"), R"({"a":[3]})");
}

TEST(Json, DataEnvelope) {
    EXPECT_EQ(xnote::api::Json::data(R"({"a":1})", 7), R"({"data":{"a":1},"rev":7})");
}

TEST(Json, ErrorEnvelope) {
    const xnote::api::Json error = xnote::api::Json::parse(xnote::api::Json::error("api.bad_request", "bad \"x\""));

    EXPECT_TRUE(error.isObject("error"));
    EXPECT_NE(xnote::api::Json::error("a.b", "m").find(R"("code":"a.b")"), std::string::npos);
    EXPECT_NE(xnote::api::Json::error("a.b", "m").find(R"("info":null)"), std::string::npos);
    EXPECT_NE(xnote::api::Json::error("a.b", "m", R"({"rev":3})").find(R"("info":{"rev":3})"), std::string::npos);
}

TEST(Json, MoveKeepsTheDocument) {
    xnote::api::Json first = xnote::api::Json::parse(R"({"a":1})");
    xnote::api::Json second = std::move(first);

    EXPECT_EQ(second.getInt("a").value_or(0), 1);
    first = xnote::api::Json::parse(R"({"b":2})");
    EXPECT_EQ(first.getInt("b").value_or(0), 2);
}
