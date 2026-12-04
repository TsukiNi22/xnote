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
##  @file Schema.cpp

File Description:
##  Unit tests of the schema, its migrations and the SQLite helpers
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/TempBase.hpp"
#include "xnote/storage/Schema.hpp"
#include "xnote/storage/Sql.hpp"
#include <gtest/gtest.h>
#include <sqlite3.h>
#include <string>

/* ------------------------------- fixture ------------------------------- */

namespace {

class SchemaTest: public ::testing::Test {
    protected:
        sqlite3* _db = nullptr;

        void SetUp(void) override    {ASSERT_EQ(sqlite3_open(":memory:", &this->_db), SQLITE_OK);};
        void TearDown(void) override {sqlite3_close_v2(this->_db);};

        std::int64_t count(const std::string& sql)
        {
            xnote::storage::Statement statement(this->_db, sql);

            return statement.step() ? statement.integer(0) : -1;
        };
};

}

/* ------------------------------- Schema ------------------------------- */

TEST_F(SchemaTest, EmptyFileIsVersionZero) {
    EXPECT_EQ(xnote::storage::Schema::getVersion(this->_db), 0);
    EXPECT_GE(xnote::storage::Schema::getLatest(), 1);
    EXPECT_EQ(static_cast<std::size_t>(xnote::storage::Schema::getLatest()), xnote::storage::Schema::getMigrations().size());
}

TEST_F(SchemaTest, MigrateToLatest) {
    EXPECT_EQ(xnote::storage::Schema::migrate(this->_db), static_cast<std::size_t>(xnote::storage::Schema::getLatest()));
    EXPECT_EQ(xnote::storage::Schema::getVersion(this->_db), xnote::storage::Schema::getLatest());
    EXPECT_EQ(this->count("SELECT count(*) FROM sqlite_schema WHERE type = 'table' AND name IN ('meta', 'records', 'revisions', 'edges')"), 4);
    EXPECT_EQ(this->count("SELECT value FROM meta WHERE key = 'change'"), 0);
}

TEST_F(SchemaTest, MigrateTwiceDoesNothing) {
    (void)xnote::storage::Schema::migrate(this->_db);
    EXPECT_EQ(xnote::storage::Schema::migrate(this->_db), 0u);
}

TEST_F(SchemaTest, TooNew) {
    xnote::storage::sql::exec(this->_db, "PRAGMA user_version = " + std::to_string(xnote::storage::Schema::getLatest() + 1));
    tests::storage::expectCode([&](void) {(void)xnote::storage::Schema::migrate(this->_db);}, utils::exception::ExternalCode::StorageSchemaTooNew);
}

/* ------------------------------- Sql ------------------------------- */

TEST_F(SchemaTest, BadStatement) {
    tests::storage::expectCode([&](void) {xnote::storage::sql::exec(this->_db, "SELEC 1");}, utils::exception::ExternalCode::StorageSql);
    tests::storage::expectCode([&](void) {xnote::storage::Statement statement(this->_db, "SELECT * FROM nothing");}, utils::exception::ExternalCode::StorageSql);
}

TEST_F(SchemaTest, TransactionRollsBack) {
    xnote::storage::sql::exec(this->_db, "CREATE TABLE t (v INTEGER)");
    {
        xnote::storage::Transaction transaction(this->_db);

        xnote::storage::sql::exec(this->_db, "INSERT INTO t VALUES (1)");
    }
    EXPECT_EQ(this->count("SELECT count(*) FROM t"), 0);
    {
        xnote::storage::Transaction transaction(this->_db);

        xnote::storage::sql::exec(this->_db, "INSERT INTO t VALUES (2)");
        transaction.commit();
    }
    EXPECT_EQ(this->count("SELECT count(*) FROM t"), 1);
}

TEST_F(SchemaTest, StatementBindAndRead) {
    xnote::storage::Statement statement(this->_db, "SELECT ?1, ?2, NULL");

    statement.bind(1, std::string_view("caf\xc3\xa9 example"));
    statement.bind(2, std::int64_t(-42));
    ASSERT_TRUE(statement.step());
    EXPECT_EQ(statement.text(0), "caf\xc3\xa9 example");
    EXPECT_EQ(statement.integer(1), -42);
    EXPECT_EQ(statement.text(2), "");
    EXPECT_FALSE(statement.step());
}

TEST(Sql, Now) {
    EXPECT_GT(xnote::storage::sql::now(), 1700000000000);
}
