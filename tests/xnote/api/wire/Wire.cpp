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
##  @file Wire.cpp

File Description:
##  Unit tests of the wire shapes: ISO time, record, list page, change event, base and session
\**************************************************************/

#include "xnote/storage/StorageType.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/api/wire/Wire.hpp"
#include <gtest/gtest.h>
#include <string>

/* ------------------------------- Wire ------------------------------- */

namespace {

xnote::storage::Record sample(const std::string& id, const std::string& data)
{
    xnote::storage::Record record;

    record.kind = "pages";
    record.id = id;
    record.data = data;
    record.rev = 3;
    record.created = 1796376600000;
    record.updated = 1796376600123;
    return record;
}

} // namespace

TEST(Wire, IsoTime) {
    EXPECT_EQ(xnote::api::Wire::iso(0), "1970-01-01T00:00:00.000Z");
    EXPECT_EQ(xnote::api::Wire::iso(1796376600000), "2026-12-04T09:30:00.000Z");
    EXPECT_EQ(xnote::api::Wire::iso(1796376600123), "2026-12-04T09:30:00.123Z");
    EXPECT_EQ(xnote::api::Wire::iso(951782400000), "2000-02-29T00:00:00.000Z"); // leap day
    EXPECT_EQ(xnote::api::Wire::iso(-1), "1969-12-31T23:59:59.999Z");
}

TEST(Wire, OpNames) {
    EXPECT_EQ(xnote::api::Wire::opName(xnote::storage::Op::Create), "create");
    EXPECT_EQ(xnote::api::Wire::opName(xnote::storage::Op::Update), "update");
    EXPECT_EQ(xnote::api::Wire::opName(xnote::storage::Op::Delete), "delete");
    EXPECT_EQ(xnote::api::Wire::opName(xnote::storage::Op::Revert), "revert");
}

TEST(Wire, Record) {
    EXPECT_EQ(xnote::api::Wire::record(sample("a1", R"({"title":"T","body":"B"})")),
              R"({"id":"a1","rev":3,"created":"2026-12-04T09:30:00.000Z","updated":"2026-12-04T09:30:00.123Z","data":{"title":"T","body":"B"}})");
}

TEST(Wire, RecordReducedToFields) {
    const std::string json = xnote::api::Wire::record(sample("a1", R"({"title":"T","body":"B"})"), {"title"});

    EXPECT_NE(json.find(R"("data":{"title":"T"})"), std::string::npos);
    EXPECT_EQ(json.find("body"), std::string::npos);
}

TEST(Wire, ListWithNext) {
    xnote::storage::Page page;

    page.records = {sample("a1", "{}"), sample("a2", "{}")};
    page.next = "2";
    page.rev = 9;
    const std::string json = xnote::api::Wire::list(page);

    EXPECT_NE(json.find(R"("rev":9)"), std::string::npos);
    EXPECT_NE(json.find(R"("next":"2")"), std::string::npos);
    EXPECT_NE(json.find(R"("id":"a2")"), std::string::npos);
}

TEST(Wire, LastPageHasANullNext) {
    xnote::storage::Page page;

    EXPECT_EQ(xnote::api::Wire::list(page), R"({"data":[],"rev":0,"next":null})");
}

TEST(Wire, Change) {
    xnote::storage::Change change;

    change.op = xnote::storage::Op::Update;
    change.kind = "tasks";
    change.id = "t1";
    change.rev = 4;
    change.number = 12;
    change.author.name = "alice";
    const std::string json = xnote::api::Wire::change("main", change);

    EXPECT_NE(json.find(R"("base":"main")"), std::string::npos);
    EXPECT_NE(json.find(R"("op":"update")"), std::string::npos);
    EXPECT_NE(json.find(R"("kind":"tasks")"), std::string::npos);
    EXPECT_NE(json.find(R"("id":"t1")"), std::string::npos);
    EXPECT_NE(json.find(R"("rev":4)"), std::string::npos);
    EXPECT_NE(json.find("alice"), std::string::npos);
}

TEST(Wire, Base) {
    xnote::api::BaseInfo info;

    info.id = "main";
    info.name = "Notes";
    info.mode = "notebook";
    info.owner = "me";
    info.created = "2026-12-04";
    info.locked = true;
    const std::string json = xnote::api::Wire::base(info);

    EXPECT_NE(json.find(R"("id":"main")"), std::string::npos);
    EXPECT_NE(json.find(R"("mode":"notebook")"), std::string::npos);
    EXPECT_NE(json.find(R"("kind":"open")"), std::string::npos);
    EXPECT_NE(json.find(R"("locked":true)"), std::string::npos);
    EXPECT_NE(json.find(R"("open":true)"), std::string::npos);
    EXPECT_NE(json.find(R"("encrypted":false)"), std::string::npos);
    EXPECT_NE(json.find(R"("sensitive":false)"), std::string::npos);
    EXPECT_NE(json.find(R"("displayName":null)"), std::string::npos);
    EXPECT_NE(json.find(R"("refused":false)"), std::string::npos);
    EXPECT_NE(json.find(R"("name":null)"), std::string::npos); // locked: the real fields are encrypted
    EXPECT_NE(json.find(R"("owner":null)"), std::string::npos);
    EXPECT_NE(json.find(R"("created":null)"), std::string::npos);
}

TEST(Wire, BaseUnlockedSealedWithADisplayName) {
    xnote::api::BaseInfo info;

    info.id = "b-0123456789ab";
    info.alias = "Otter";
    info.displayName = "Holiday photos";
    info.name = "Accounts";
    info.owner = "me";
    info.created = "2026-12-04";
    info.mode = "vault";
    info.kind = "sealed";
    info.level = 3;
    info.readOnly = true;
    info.refused = true;
    const std::string json = xnote::api::Wire::base(info);

    EXPECT_NE(json.find(R"("alias":"Otter")"), std::string::npos);
    EXPECT_NE(json.find(R"("displayName":"Holiday photos")"), std::string::npos);
    EXPECT_NE(json.find(R"("name":"Accounts")"), std::string::npos);
    EXPECT_NE(json.find(R"("owner":"me")"), std::string::npos);
    EXPECT_NE(json.find(R"("kind":"sealed")"), std::string::npos);
    EXPECT_NE(json.find(R"("level":3)"), std::string::npos);
    EXPECT_NE(json.find(R"("encrypted":true)"), std::string::npos);
    EXPECT_NE(json.find(R"("sensitive":true)"), std::string::npos);
    EXPECT_NE(json.find(R"("readOnly":true)"), std::string::npos);
    EXPECT_NE(json.find(R"("refused":true)"), std::string::npos);
}

TEST(Wire, BaseShowsReadOnlyOnlyWhenUnlocked) {
    xnote::api::BaseInfo info;

    info.readOnly = true;
    info.locked = true;
    EXPECT_NE(xnote::api::Wire::base(info).find(R"("readOnly":false)"), std::string::npos);
}

TEST(Wire, Session) {
    xnote::api::SessionInfo info;

    info.version = "1.5.0";
    const std::string json = xnote::api::Wire::session(info);

    EXPECT_NE(json.find(R"("role":"owner")"), std::string::npos);
    EXPECT_NE(json.find(R"("version":"1.5.0")"), std::string::npos);
    EXPECT_NE(json.find(R"("route":"direct")"), std::string::npos);
    EXPECT_NE(json.find(R"("readOnly":false)"), std::string::npos);
    EXPECT_NE(json.find(R"("launchBase":null)"), std::string::npos);
    info.launchBase = "case-example";
    EXPECT_NE(xnote::api::Wire::session(info).find(R"("launchBase":"case-example")"), std::string::npos);
    EXPECT_NE(json.find(R"("window":{"kind":"none","name":""})"), std::string::npos); // no front-end named: the address is printed
    info.windowKind = "webview";
    info.windowName = "webkitgtk-6.0";
    EXPECT_NE(xnote::api::Wire::session(info).find(R"("window":{"kind":"webview","name":"webkitgtk-6.0"})"), std::string::npos);
}
