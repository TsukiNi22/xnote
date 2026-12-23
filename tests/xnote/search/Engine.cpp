/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 07/12/2026 by @author Tsukini

File Name:
##  @file Engine.cpp

File Description:
##  Engine on a real base: the POC cases of search.test.js, the triggers on every write path, migration 3, rebuild, timing
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/search/SearchType.hpp"
#include "xnote/storage/TempBase.hpp"
#include "xnote/storage/Schema.hpp"
#include "xnote/search/Engine.hpp"
#include "xnote/search/Index.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/storage/Sql.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <sqlite3.h>
#include <iostream>
#include <chrono>
#include <string>
#include <vector>

using utils::exception::ExternalCode;

/* ------------------------------- fixture ------------------------------- */

namespace {

class EngineTest: public ::testing::Test {
    protected:
        tests::storage::TempBase _temp;
        xnote::storage::Base _base{this->_temp.getFolder()};
        xnote::storage::Repository _repository{this->_base};
        xnote::storage::Author _me{"Ada example", false};

        void SetUp(void) override {this->_base.open();};

        // The 5 documents of web/tests/core/search.test.js
        void poc(void)
        {
            this->_repository.create("pages", R"({"title":"Sensor calibration","tags":["hardware"],"body":"How to calibrate the pressure sensor of the buoy in the darkroom.","lang":"en"})", this->_me, "p1");
            this->_repository.create("pages", R"({"title":"Recette du pain au levain","tags":["cuisine"],"body":"Farine, eau, sel et levain. Pétrir puis laisser reposer la pâte.","lang":"fr"})", this->_me, "p2");
            this->_repository.create("pages", R"({"title":"Photographie de nuit","tags":["photo"],"body":"Réglages pour la photographie de nuit en bord de mer.","lang":"fr"})", this->_me, "p3");
            this->_repository.create("tasks", R"({"title":"Order spare sensor cables","tags":["hardware"],"note":"Check the darkroom log before ordering.","lang":"en"})", this->_me, "t1");
            this->_repository.create("snippets", R"({"title":"Parse CSV in python","tags":["python"],"code":"import csv reader rows","lang":"en"})", this->_me, "s1");
        };

        xnote::search::Results search(const std::string& text, const std::vector<std::string>& kinds = {})
        {
            xnote::search::Query query;

            query.text = text;
            query.kinds = kinds;
            query.lang = "en";
            return xnote::search::Engine(this->_base).search(query);
        };

        std::vector<std::string> ids(const std::string& text)
        {
            std::vector<std::string> out;

            for (const xnote::search::Result& result: this->search(text).results)
                out.push_back(result.id);
            return out;
        };

        bool finds(const std::string& text, const std::string& id)
        {
            const std::vector<std::string> found = this->ids(text);

            return std::find(found.begin(), found.end(), id) != found.end();
        };

        std::int64_t count(const std::string& sql)
        {
            xnote::storage::Statement statement(this->_base.getHandle(), sql);

            return statement.step() ? statement.integer(0) : -1;
        };
};

}

/* ------------------------------- search.test.js ------------------------------- */

TEST_F(EngineTest, PocCases) {
    this->poc();
    ASSERT_FALSE(this->ids("sensor calibration").empty());
    EXPECT_EQ(this->ids("sensor calibration")[0], "p1");
    ASSERT_FALSE(this->ids("calibraiton").empty());
    EXPECT_EQ(this->ids("calibraiton")[0], "p1");
    EXPECT_TRUE(this->finds("sensr", "p1"));
    EXPECT_TRUE(this->finds("petrir", "p2"));
    EXPECT_TRUE(this->finds("fotografi", "p3"));
    EXPECT_TRUE(this->finds("calib", "p1"));
    EXPECT_TRUE(this->finds("darkroomlog", "t1"));
    EXPECT_EQ(this->ids("sensor cables"), (std::vector<std::string>{"t1"}));
    EXPECT_EQ(this->ids("#python"), (std::vector<std::string>{"s1"}));
}

TEST_F(EngineTest, FacetsSuggestionCompletion) {
    this->poc();
    const xnote::search::Results sensor = this->search("sensor");
    const xnote::search::Results typo = this->search("calibraiton");
    const xnote::search::Results calib = this->search("calib");

    EXPECT_GE(sensor.facets.kinds.at("pages"), 1u);
    EXPECT_GE(sensor.facets.kinds.at("tasks"), 1u);
    EXPECT_EQ(sensor.total, 2u);
    EXPECT_FALSE(sensor.approx);
    ASSERT_FALSE(sensor.facets.tags.empty());
    EXPECT_EQ(sensor.facets.tags[0].tag, "hardware");
    EXPECT_EQ(sensor.facets.tags[0].count, 2u);
    EXPECT_TRUE(typo.hasSuggestion);
    EXPECT_EQ(typo.suggestion, "calibration");
    EXPECT_TRUE(calib.completion == "rate" || calib.completion == "ration") << calib.completion;
    EXPECT_TRUE(calib.partial);
    EXPECT_FALSE(this->search("calib ").partial);
}

TEST_F(EngineTest, TiersHighlightsAndKinds) {
    this->poc();
    const xnote::search::Results sensor = this->search("sensor");
    const xnote::search::Results tasks = this->search("sensor", {"tasks"});

    ASSERT_EQ(sensor.results.size(), 2u);
    EXPECT_EQ(sensor.results[0].id, "p1"); // prefix of the title before a word of the title
    EXPECT_EQ(sensor.results[0].tier, xnote::search::Tier::Prefix);
    EXPECT_EQ(sensor.results[0].title.text, "Sensor calibration");
    ASSERT_EQ(sensor.results[0].title.ranges.size(), 1u);
    EXPECT_EQ(sensor.results[0].title.ranges[0].start, 0u);
    EXPECT_EQ(sensor.results[0].title.ranges[0].end, 6u);
    EXPECT_EQ(sensor.results[1].tier, xnote::search::Tier::Word);
    ASSERT_EQ(tasks.results.size(), 1u);
    EXPECT_EQ(tasks.results[0].id, "t1");
    EXPECT_EQ(tasks.total, 1u);
    EXPECT_EQ(tasks.facets.kinds.at("pages"), 1u); // the facets keep every kind
}

TEST_F(EngineTest, OrFallbackAndEmpty) {
    this->poc();
    const xnote::search::Results some = this->search("sensor zzzqqq");

    EXPECT_TRUE(some.orFallback);
    EXPECT_FALSE(some.results.empty());
    EXPECT_TRUE(this->search("").results.empty());
    EXPECT_TRUE(this->search("   ").results.empty());
    EXPECT_TRUE(this->search("zzzqqq").results.empty());
}

TEST_F(EngineTest, InvalidQueries) {
    const std::string info = tests::storage::expectCode([&]() {(void)this->search(std::string(300, 'a'));}, ExternalCode::SearchInvalidQuery);

    EXPECT_EQ(info.find("aaaa"), std::string::npos); // never the text
    (void)tests::storage::expectCode([&]() {(void)this->search("a\x01" "b");}, ExternalCode::SearchInvalidQuery);
    (void)tests::storage::expectCode([&]() {(void)this->search("a b c d e f g h i j k l m n o p q");}, ExternalCode::SearchInvalidQuery);
    (void)tests::storage::expectCode([&]() {(void)this->search("#a #b #c #d #e #f #g #h #i");}, ExternalCode::SearchInvalidQuery);
}

TEST_F(EngineTest, Languages) {
    this->_repository.create("pages", R"({"title":"Tide table","body":"Low water","lang":"en","tr":{"fr":{"title":"Table des marées","body":"Basse mer"}}})", this->_me, "p1");
    xnote::search::Query query;

    query.text = "marees";
    query.lang = "en";
    const xnote::search::Results french = xnote::search::Engine(this->_base).search(query);
    ASSERT_EQ(french.results.size(), 1u);
    EXPECT_EQ(french.results[0].lang, "fr");
    EXPECT_EQ(french.results[0].title.text, "Table des marées");
    query.text = "table";
    query.lang = "fr";
    const xnote::search::Results both = xnote::search::Engine(this->_base).search(query);
    ASSERT_EQ(both.results.size(), 1u); // one result per record
    EXPECT_EQ(both.results[0].lang, "fr");
    EXPECT_TRUE(this->ids("low water marees").empty()); // the words are ANDed inside one language view
}

TEST_F(EngineTest, CompletionCalls) {
    this->poc();
    const xnote::search::Engine engine(this->_base);
    const std::vector<xnote::search::Term> terms = engine.terms("calib", 8);
    const std::vector<xnote::search::Result> titles = engine.titles("sens", {}, 8);
    const std::vector<xnote::search::TagCount> tags = engine.tags("hard", 8);

    ASSERT_FALSE(terms.empty());
    EXPECT_EQ(terms[0].term.rfind("calib", 0), 0u);
    ASSERT_EQ(titles.size(), 2u); // p1 (title start), then t1 (a word of the title)
    EXPECT_EQ(titles[0].id, "p1");
    EXPECT_EQ(titles[1].id, "t1");
    ASSERT_EQ(tags.size(), 1u);
    EXPECT_EQ(tags[0].tag, "hardware");
    EXPECT_EQ(tags[0].count, 2u);
    EXPECT_EQ(engine.suggest("calibraiton"), "calibration");
    EXPECT_EQ(engine.suggest("calibration"), "");
}

/* ------------------------------- triggers ------------------------------- */

TEST_F(EngineTest, WritePaths) {
    const xnote::storage::Record created = this->_repository.create("pages", R"({"title":"Heron notes","body":"kestrel"})", this->_me, "p1");

    EXPECT_TRUE(this->finds("kestrel", "p1"));
    const xnote::storage::Record updated = this->_repository.update("pages", "p1", R"({"title":"Heron notes","body":"osprey"})", created.rev, this->_me);
    EXPECT_FALSE(this->finds("kestrel", "p1"));
    EXPECT_TRUE(this->finds("osprey", "p1"));
    EXPECT_EQ(this->count("SELECT count(*) FROM search_terms WHERE term = 'kestrel'"), 0); // df back to 0: the term is gone
    const xnote::storage::Record removed = this->_repository.remove("pages", "p1", updated.rev, this->_me);
    EXPECT_FALSE(this->finds("osprey", "p1"));
    EXPECT_FALSE(this->finds("heron", "p1"));
    (void)this->_repository.revert("pages", "p1", 1, this->_me);
    EXPECT_TRUE(this->finds("kestrel", "p1"));
    (void)removed;
    EXPECT_TRUE(xnote::search::Index::check(this->_base.getHandle()));
}

TEST_F(EngineTest, BatchRollbackLeavesTheIndex) {
    this->_repository.create("pages", R"({"title":"Heron"})", this->_me, "p1");
    (void)this->search("heron"); // flushed
    const std::int64_t terms = this->count("SELECT count(*) FROM search_terms");

    EXPECT_ANY_THROW(this->_repository.batch([&]() {
        this->_repository.create("pages", R"({"title":"Pelican"})", this->_me, "p2");
        throw utils::exception::ErrorException(ExternalCode::StorageInvalidJson, "rollback");
    }));
    EXPECT_FALSE(this->finds("pelican", "p2"));
    EXPECT_EQ(this->count("SELECT count(*) FROM search_terms"), terms);
    EXPECT_EQ(this->count("SELECT count(*) FROM search_queue"), 0);
}

TEST_F(EngineTest, RowsFollowTheirTable) {
    this->_repository.create("tables", R"({"name":{"en":"Plants"},"columns":[{"id":"c1","name":{"en":"Name"},"type":"text"},{"id":"c2","name":{"en":"Kind"},"type":"select"}]})", this->_me, "t1");
    this->_repository.create("rows", R"({"table":"t1","cells":{"c1":"Basil","c2":"herb"}})", this->_me, "r1");
    EXPECT_TRUE(this->finds("basil", "r1"));
    EXPECT_TRUE(this->finds("#herb", "r1"));
    EXPECT_TRUE(this->finds("plants", "t1"));
}

TEST_F(EngineTest, NotIndexedKinds) {
    this->_repository.create("settings", R"({"title":"Secretword"})", this->_me, "content");
    EXPECT_TRUE(this->ids("secretword").empty());
    EXPECT_EQ(this->count("SELECT count(*) FROM search_terms WHERE term = 'secretword'"), 0);
}

/* ------------------------------- rebuild / migration ------------------------------- */

TEST_F(EngineTest, RebuildGivesTheSameIndex) {
    this->poc();
    (void)this->search("sensor");
    const std::int64_t terms = this->count("SELECT count(*) FROM search_terms");
    const std::int64_t rows = this->count("SELECT count(*) FROM search_rows");
    int progress = 0;

    for (int step = 0; step < 100 && progress < 100; ++step)
        progress = xnote::search::Index::rebuild(this->_base.getHandle(), std::chrono::milliseconds(200));
    EXPECT_EQ(progress, 100);
    EXPECT_EQ(this->count("SELECT count(*) FROM search_terms"), terms);
    EXPECT_EQ(this->count("SELECT count(*) FROM search_rows"), rows);
    EXPECT_TRUE(xnote::search::Index::check(this->_base.getHandle()));
    EXPECT_EQ(this->search("sensor").total, 2u);
    EXPECT_EQ(xnote::search::Index::status(this->_base.getHandle(), false).state, "ready");
}

namespace {

// A base at version 2 (before the search index) in memory, with the records of `insert`
sqlite3* old_base(const std::string& insert)
{
    sqlite3* db = nullptr;
    const std::vector<std::string_view>& migrations = xnote::storage::Schema::getMigrations();

    if (sqlite3_open(":memory:", &db) != SQLITE_OK) return nullptr;
    xnote::storage::sql::exec(db, std::string(migrations[0]));
    xnote::storage::sql::exec(db, std::string(migrations[1]));
    xnote::storage::sql::exec(db, "PRAGMA user_version = 2");
    xnote::storage::sql::exec(db, insert);
    return db;
}

int fill(sqlite3* db)
{
    int progress = 0;

    for (int step = 0; step < 10000 && progress < 100; ++step)
        progress = xnote::search::Index::rebuild(db, std::chrono::milliseconds(200));
    return progress;
}

}

TEST(SearchMigration, IndexesAnOldBaseAndRunsTwice) {
    sqlite3* db = old_base(R"(INSERT INTO records (kind, id, data, rev, created, updated) VALUES ('pages', 'p1', '{"title":"Kestrel notes"}', 1, 1, 1), ('pages', 'p2', '{"title":"Gone kestrel"}', 1, 1, 1))");
    const std::vector<std::string_view>& migrations = xnote::storage::Schema::getMigrations();

    ASSERT_NE(db, nullptr);
    ASSERT_GE(migrations.size(), 3u);
    xnote::storage::sql::exec(db, "UPDATE records SET deleted = 1 WHERE id = 'p2'");
    EXPECT_EQ(xnote::storage::Schema::migrate(db), migrations.size() - 2);
    for (int run = 0; run < 2; ++run) {
        if (run == 1) xnote::storage::sql::exec(db, std::string(migrations[2])); // run twice: the same index
        EXPECT_TRUE(xnote::search::Index::building(db)); // the migration leaves an empty index, filled in steps
        EXPECT_EQ(fill(db), 100);
        (void)xnote::search::Index::flush(db);
        xnote::storage::Statement df(db, "SELECT df FROM search_terms WHERE term = 'kestrel'");
        xnote::storage::Statement found(db, "SELECT count(*) FROM search WHERE search MATCH 'kestrel'");

        ASSERT_TRUE(df.step());
        EXPECT_EQ(df.integer(0), 1);
        ASSERT_TRUE(found.step());
        EXPECT_EQ(found.integer(0), 1);
    }
    EXPECT_FALSE(xnote::search::Index::building(db));
    EXPECT_TRUE(xnote::search::Index::check(db));
    sqlite3_close_v2(db);
}

TEST(SearchMigration, ANewBaseIsNotBuilding) {
    sqlite3* db = old_base("SELECT 1");

    ASSERT_NE(db, nullptr);
    (void)xnote::storage::Schema::migrate(db);
    EXPECT_FALSE(xnote::search::Index::building(db));
    EXPECT_EQ(xnote::search::Index::status(db, false).state, "ready");
    sqlite3_close_v2(db);
}

// 5.Z: the fill in the migration took 85 s at 100 000 records; the migration now only marks the index to build
TEST(SearchMigration, HundredThousandRecordsUnderFiveSeconds) {
    sqlite3* db = old_base("WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 100000) "
        "INSERT INTO records (kind, id, data, rev, created, updated) SELECT 'pages', 'p' || i, json_object('title', 'Note ' || i || ' heron', 'body', 'kestrel seen at the coast example ' || (i % 97)), 1, 1, 1 FROM n");
    ASSERT_NE(db, nullptr);
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

    (void)xnote::storage::Schema::migrate(db);
    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    const xnote::search::Status status = xnote::search::Index::status(db, false);

    std::cout << "[ timing ] migration 3 at 100 000 records: " << ms << " ms" << std::endl;
    EXPECT_LT(ms, 5000);
    EXPECT_EQ(xnote::storage::Schema::getVersion(db), xnote::storage::Schema::getLatest());
    EXPECT_EQ(status.state, "building");
    EXPECT_EQ(status.pending, 100000u);
    EXPECT_EQ(status.progress, 0);
    sqlite3_close_v2(db);
}

// The state just after migration 3 on a base with records: the index emptied and marked to build
TEST_F(EngineTest, PartialResultsWhileBuildingThenResumeAfterAClose) {
    for (int i = 0; i < 1000; ++i)
        this->_repository.create("pages", "{\"title\":\"Heron " + std::to_string(i) + "\",\"body\":\"tide log\"}", this->_me, "h" + std::to_string(i));
    EXPECT_EQ(this->search("heron").total, 1000u);
    const std::int64_t terms = this->count("SELECT count(*) FROM search_terms");
    const std::int64_t rows = this->count("SELECT count(*) FROM search_rows");

    xnote::storage::sql::exec(this->_base.getHandle(), std::string(xnote::storage::Schema::getMigrations()[2]));
    EXPECT_TRUE(xnote::search::Index::building(this->_base.getHandle()));
    EXPECT_EQ(this->search("heron").total, 0u);
    EXPECT_LT(xnote::search::Index::rebuild(this->_base.getHandle(), std::chrono::milliseconds(0)), 100); // one batch
    {
        const xnote::search::Results partial = this->search("heron");

        EXPECT_GT(partial.total, 0u);
        EXPECT_LT(partial.total, 1000u);
        EXPECT_EQ(partial.index.state, "building");
        EXPECT_EQ(partial.index.pending, 1000u - partial.total);
        EXPECT_GT(partial.index.progress, 0);
        EXPECT_LT(partial.index.progress, 100);
    }
    this->_repository.create("pages", R"({"title":"Heron written meanwhile"})", this->_me, "late"); // the triggers index it, the fill skips it
    this->_base.close(); // a crash or a restart between two steps
    this->_base.open();
    EXPECT_TRUE(xnote::search::Index::building(this->_base.getHandle()));
    EXPECT_EQ(fill(this->_base.getHandle()), 100);
    EXPECT_EQ(this->search("heron").total, 1001u);
    EXPECT_EQ(this->search("heron").index.state, "ready");
    EXPECT_EQ(this->search("heron").index.progress, 100);
    EXPECT_EQ(this->count("SELECT count(*) FROM search_rows"), rows + 1);
    EXPECT_GE(this->count("SELECT count(*) FROM search_terms"), terms);
    EXPECT_TRUE(xnote::search::Index::check(this->_base.getHandle()));
}

/* ------------------------------- timing ------------------------------- */

TEST_F(EngineTest, TenThousandRecords) {
    const std::vector<std::string> words = {"heron", "kestrel", "osprey", "pelican", "plover", "curlew", "gannet", "puffin", "dunlin", "avocet"};
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

    this->_repository.batch([&]() {
        for (int i = 0; i < 10000; ++i)
            this->_repository.create("pages", "{\"title\":\"Note " + std::to_string(i) + " " + words[i % 10] + "\",\"body\":\"" + words[(i / 10) % 10] + " seen at the coast example " + std::to_string(i % 97) + "\"}", this->_me);
    });
    const long long write = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    (void)this->search("heron"); // the queue goes into FTS5 once
    const std::chrono::steady_clock::time_point query = std::chrono::steady_clock::now();
    const xnote::search::Results heron = this->search("heron");
    const xnote::search::Results typo = this->search("kestrl");
    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - query).count();

    EXPECT_EQ(heron.total, 1900u); // title (1 000) + body (1 000) - both (100)
    EXPECT_EQ(heron.results.size(), 20u);
    EXPECT_TRUE(heron.more);
    EXPECT_FALSE(typo.results.empty());
    std::cout << "[ timing ] 10 000 records: write " << write << " ms, 2 queries " << ms << " ms" << std::endl;
    EXPECT_LT(ms, 5000);
}
