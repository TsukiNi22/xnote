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
##  @file TablesBase.cpp

File Description:
##  Tests of the tables on real bases: Open and sealed, transactions, restore, limits, read-only and the time of 10 000 rows
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/RepositoryRecords.hpp"
#include "xnote/notebook/tables/RowEngine.hpp"
#include "xnote/storage/sealed/SealedTest.hpp"
#include "xnote/notebook/tables/Tables.hpp"
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/storage/TempBase.hpp"
#include "tools/ExpectCode.hpp"
#include "tools/Timing.hpp"
#include <gtest/gtest.h>
#include <type_traits>
#include <functional>
#include <stdexcept>
#include <chrono>
#include <cstdio>
#include <thread>
#include <memory>
#include <string>
#include <vector>

using xnote::notebook::tables::RowEngine;
using xnote::notebook::tables::RowQuery;
using xnote::notebook::tables::BulkResult;
using xnote::notebook::tables::Tables;
using utils::exception::ExternalCode;

namespace {

const char* TABLE = R"({
  "name": "Items",
  "columns": [
    {"id": "name", "name": "Name", "type": "text"},
    {"id": "status", "name": "Status", "type": "select", "options": ["Idea", "Planned", "In progress", "Done"]},
    {"id": "budget", "name": "Budget", "type": "number"},
    {"id": "tags", "name": "Tags", "type": "multiselect", "options": ["hardware", "software"]},
    {"id": "stars", "name": "Stars", "type": "rating"},
    {"id": "due", "name": "Due", "type": "date"},
    {"id": "spec", "name": "Spec", "type": "relation"}
  ],
  "views": [{"id": "all", "name": "All", "type": "table", "filters": [], "sorts": []}]
})";

const xnote::storage::Author ME{"Ada example", false};

// Run `work` on the worker of the base, with the Tables service on its repository
template <typename Function>
std::invoke_result_t<Function, Tables&, xnote::storage::Repository&> onBase(xnote::storage::BaseWorker& worker, Function work)
{
    return worker.submit([work](xnote::storage::Repository& repository) {
        xnote::notebook::RepositoryRecords records(repository);
        Tables tables(records);

        return work(tables, repository);
    }).get();
}

std::string rowJson(const int i)
{
    const char* status[] = {"Idea", "Planned", "In progress", "Done"};

    return R"({"table":"items","cells":{"name":"Item )" + std::to_string(i * 7919 % 10000) + R"(","status":")" + status[i % 4] + R"(","budget":)" + std::to_string(i * 31 % 1000) + R"(,"stars":)" + std::to_string(i % 6) + R"(,"tags":[")" + (i % 2 ? "hardware" : "software") + R"("]}})";
}

}

/* ------------------------------- an Open base ------------------------------- */

class OpenTables: public ::testing::Test {
    protected:
        tests::storage::TempBase _temp;
        std::unique_ptr<xnote::storage::BaseWorker> _worker;

        void SetUp(void) override
        {
            this->_worker = std::make_unique<xnote::storage::BaseWorker>(this->_temp.getFolder());
            (void)onBase(*this->_worker, [](Tables& tables, xnote::storage::Repository&) {return tables.create("tables", TABLE, ME, "items");});
        }
};

TEST_F(OpenTables, RowsAndQueryOnARealBase) {
    onBase(*this->_worker, [](Tables& tables, xnote::storage::Repository&) {
        (void)tables.create("rows", rowJson(1), ME, "items.a");
        (void)tables.create("rows", rowJson(2), ME, "items.b");
        (void)tables.create("rows", R"({"table":"items","cells":{"name":"Linked","spec":["home"]}})", ME, "items.c");
        RowQuery query;

        query.sorts = std::vector<xnote::notebook::tables::Sort>{RowEngine::parseSort("budget:desc")};
        const xnote::notebook::tables::RowAnswer answer = tables.query("items", query);

        EXPECT_EQ(answer.total, 3u);
        EXPECT_EQ(answer.rows[0].id, "items.b"); // 62 > 31
        return 0;
    });
    const std::vector<xnote::storage::Edge> backlinks = this->_worker->submit([](xnote::storage::Repository& repository) {return repository.getBacklinks({"pages", "home"});}).get();

    ASSERT_EQ(backlinks.size(), 1u);
    EXPECT_EQ(backlinks[0].from.id, "items.c");
}

TEST_F(OpenTables, ThePrefixListsOneTable) {
    this->_worker->submit([](xnote::storage::Repository& repository) {
        xnote::storage::Query query;

        (void)repository.create("rows", "{}", ME, "items.a");
        (void)repository.create("rows", "{}", ME, "items.b");
        (void)repository.create("rows", "{}", ME, "items2.a"); // another table whose name starts the same
        (void)repository.create("rows", "{}", ME, "other.a");
        query.kind = "rows";
        query.prefix = "items.";
        EXPECT_EQ(repository.list(query).records.size(), 2u);
        EXPECT_EQ(repository.count(query), 2u);
        query.prefix = "items";
        EXPECT_EQ(repository.list(query).records.size(), 3u);
        query.prefix = "";
        EXPECT_EQ(repository.count(query), 4u);
        query.prefix = "nothing.";
        EXPECT_EQ(repository.count(query), 0u);
        query.prefix = "items.";
        query.limit = 1;
        const xnote::storage::Page page = repository.list(query);

        EXPECT_EQ(page.records.size(), 1u);
        EXPECT_FALSE(page.next.empty());
        query.cursor = page.next;
        EXPECT_EQ(repository.list(query).records[0].id, "items.b");
    }).get();
}

TEST_F(OpenTables, TheCountSkipsTheDeletedOnRequest) {
    this->_worker->submit([](xnote::storage::Repository& repository) {
        xnote::storage::Query query;
        const xnote::storage::Record record = repository.create("rows", "{}", ME, "items.a");

        (void)repository.create("rows", "{}", ME, "items.b");
        (void)repository.remove("rows", "items.a", record.rev, ME);
        query.kind = "rows";
        query.prefix = "items.";
        EXPECT_EQ(repository.count(query), 1u);
        query.withDeleted = true;
        EXPECT_EQ(repository.count(query), 2u);
    }).get();
}

TEST_F(OpenTables, ABatchIsAllOrNothing) {
    this->_worker->submit([](xnote::storage::Repository& repository) {
        const std::uint64_t before = repository.getChangeNumber();

        EXPECT_THROW(repository.batch([&] {
            (void)repository.create("rows", "{}", ME, "items.a");
            (void)repository.create("rows", "{}", ME, "items.b");
            throw utils::exception::ErrorException(ExternalCode::StorageConflict, "stop");
        }), utils::exception::ErrorException);
        EXPECT_FALSE(repository.get("rows", "items.a").has_value());
        EXPECT_EQ(repository.getChangeNumber(), before);
        EXPECT_TRUE(repository.takeChanges().size() <= 1); // only the table created in the fixture
        // a failing write inside rolls back the writes before it
        tests::tools::expectCode([&] {
            repository.batch([&] {
                (void)repository.create("rows", "{}", ME, "items.a");
                (void)repository.create("rows", "{}", ME, "items.a"); // taken
            });
        }, ExternalCode::StorageConflict);
        EXPECT_FALSE(repository.get("rows", "items.a").has_value());
        // and a good batch keeps everything, its quiet kind out of the change queue
        (void)repository.takeChanges();
        repository.batch([&] {
            (void)repository.create("rows", "{}", ME, "items.a");
            (void)repository.create("tables", "{}", ME, "t2");
        }, "rows");
        EXPECT_TRUE(repository.get("rows", "items.a").has_value());
        const std::vector<xnote::storage::Change> changes = repository.takeChanges();

        ASSERT_EQ(changes.size(), 1u);
        EXPECT_EQ(changes[0].kind, "tables");
        // a batch inside a batch
        repository.batch([&] {
            repository.batch([&] {(void)repository.create("rows", "{}", ME, "items.n1");});
            (void)repository.create("rows", "{}", ME, "items.n2");
        });
        EXPECT_TRUE(repository.get("rows", "items.n2").has_value());
        EXPECT_THROW(repository.batch([&] {
            repository.batch([&] {(void)repository.create("rows", "{}", ME, "items.n3");});
            throw utils::exception::ErrorException(ExternalCode::StorageConflict, "stop");
        }), utils::exception::ErrorException);
        EXPECT_FALSE(repository.get("rows", "items.n3").has_value());
    }).get();
}

TEST_F(OpenTables, ARetypeRollsBackWhenARowFails) {
    onBase(*this->_worker, [](Tables& tables, xnote::storage::Repository& repository) {
        const std::uint64_t rev = repository.get("tables", "items")->rev;

        (void)tables.create("rows", rowJson(1), ME, "items.a");
        (void)tables.create("rows", rowJson(2), ME, "items.b");
        // a stale revision of the table: nothing is written
        tests::tools::expectCode([&] {(void)tables.retype("items", "budget", "text", "", "", false, "en", rev + 7, ME);}, ExternalCode::StorageConflict);
        EXPECT_EQ(repository.get("tables", "items")->rev, rev);
        const BulkResult done = tables.retype("items", "budget", "text", "", "", false, "en", rev, ME);

        EXPECT_EQ(done.rows, 2u);
        EXPECT_EQ(repository.get("tables", "items")->rev, rev + 1);
        return 0;
    });
}

TEST_F(OpenTables, DeleteAndRestoreATable) {
    onBase(*this->_worker, [](Tables& tables, xnote::storage::Repository& repository) {
        (void)tables.create("rows", rowJson(1), ME, "items.a");
        (void)tables.create("rows", rowJson(2), ME, "items.b");
        const xnote::storage::Record b = *repository.get("rows", "items.b");

        (void)tables.remove("rows", "items.b", b.rev, ME);
        std::this_thread::sleep_for(std::chrono::milliseconds(5)); // the rows are told apart by their time of deletion (ms)
        const xnote::storage::Record table = *repository.get("tables", "items");
        const xnote::storage::Record removed = tables.remove("tables", "items", table.rev, ME);

        EXPECT_TRUE(repository.get("rows", "items.a")->deleted);
        (void)repository.takeChanges();
        const xnote::storage::Record back = tables.update("tables", "items", table.data, removed.rev, ME, xnote::storage::Op::Revert);

        EXPECT_FALSE(back.deleted);
        EXPECT_FALSE(repository.get("rows", "items.a")->deleted);
        EXPECT_TRUE(repository.get("rows", "items.b")->deleted);
        EXPECT_EQ(tables.query("items", RowQuery()).total, 1u);
        return 0;
    });
}

TEST_F(OpenTables, TheChangesOfACascadeSkipTheRows) {
    onBase(*this->_worker, [](Tables& tables, xnote::storage::Repository& repository) {
        for (int i = 0; i < 20; i++) (void)tables.create("rows", rowJson(i), ME, "items.r" + std::to_string(i));
        (void)repository.takeChanges();
        (void)tables.remove("tables", "items", repository.get("tables", "items")->rev, ME);
        const std::vector<xnote::storage::Change> changes = repository.takeChanges();

        EXPECT_EQ(changes.size(), 1u); // the table: no change per row
        if (!changes.empty()) {
            EXPECT_EQ(changes[0].kind, "tables");
            EXPECT_EQ(changes[0].op, xnote::storage::Op::Delete);
        }
        return 0;
    });
}

TEST_F(OpenTables, ARowLimitOfTwentyThousand) {
    (void)onBase(*this->_worker, [](Tables& tables, xnote::storage::Repository& repository) {
        repository.batch([&] {
            for (int i = 0; i < 20000; i++) (void)repository.create("rows", R"({"table":"items","cells":{}})", ME, "items.r" + std::to_string(i));
        }, "rows");
        tests::tools::expectCode([&] {(void)tables.create("rows", R"({"table":"items","cells":{}})", ME, "items.over");}, ExternalCode::NotebookLimit);
        // deleted rows do not count
        const xnote::storage::Record last = *repository.get("rows", "items.r19999");

        (void)tables.remove("rows", "items.r19999", last.rev, ME);
        EXPECT_NO_THROW((void)tables.create("rows", R"({"table":"items","cells":{}})", ME, "items.fits"));
        return 0;
    });
}

TEST_F(OpenTables, TenThousandRowsOnAnOpenBase) {
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

    (void)onBase(*this->_worker, [](Tables& tables, xnote::storage::Repository& repository) {
        repository.batch([&] {
            for (int i = 0; i < 10000; i++) (void)tables.create("rows", rowJson(i), ME, "items.r" + std::to_string(i));
        }, "rows");
        return 0;
    });
    const std::chrono::steady_clock::time_point filled = std::chrono::steady_clock::now();

    RowQuery query;

    query.filters = std::vector<xnote::notebook::tables::Filter>{RowEngine::parseFilter("status:neq:Done"), RowEngine::parseFilter("budget:gte:200"), RowEngine::parseFilter("tags:has:hardware")};
    query.sorts = std::vector<xnote::notebook::tables::Sort>{RowEngine::parseSort("status:asc"), RowEngine::parseSort("name:desc")};
    query.group = "status";
    query.sums.push_back(RowEngine::parseSum("budget:sum"));
    const xnote::notebook::tables::RowAnswer answer = onBase(*this->_worker, [&query](Tables& tables, xnote::storage::Repository&) {return tables.query("items", query);});
    const std::chrono::steady_clock::time_point queried = std::chrono::steady_clock::now();
    const std::function<long long(const std::chrono::steady_clock::time_point&, const std::chrono::steady_clock::time_point&)> ms = [](const std::chrono::steady_clock::time_point& from, const std::chrono::steady_clock::time_point& to) {return static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(to - from).count());};

    std::printf("[ timing ] 10000 rows created: %lld ms; a query with 3 filters, 2 sorts, a group and a sum: %lld ms\n", ms(start, filled), ms(filled, queried));
    EXPECT_EQ(answer.tableRows, 10000u);
    EXPECT_EQ(answer.rows.size(), 100u);
    EXPECT_GT(answer.total, 1000u);
    EXPECT_LT(ms(filled, queried), 3000 * tests::tools::TIME_FACTOR);
    // a bulk retype of one column over 10 000 rows
    const std::uint64_t rev = onBase(*this->_worker, [](Tables&, xnote::storage::Repository& repository) {return repository.get("tables", "items")->rev;});
    const std::chrono::steady_clock::time_point began = std::chrono::steady_clock::now();
    const BulkResult result = onBase(*this->_worker, [rev](Tables& tables, xnote::storage::Repository&) {return tables.retype("items", "budget", "text", "", "", false, "en", rev, ME);});

    std::printf("[ timing ] retype of one column over 10000 rows: %lld ms\n", ms(began, std::chrono::steady_clock::now()));
    EXPECT_GT(result.rows, 9000u);
    EXPECT_LT(ms(began, std::chrono::steady_clock::now()), 15000 * tests::tools::TIME_FACTOR);
}

TEST(TablesReadOnly, EveryWriteIsRefused) {
    tests::storage::TempBase temp;
    {
        xnote::storage::BaseWorker worker(temp.getFolder());

        (void)onBase(worker, [](Tables& tables, xnote::storage::Repository&) {
            (void)tables.create("tables", TABLE, ME, "items");
            return tables.create("rows", rowJson(1), ME, "items.a");
        });
    }
    xnote::storage::BaseWorker worker(temp.getFolder(), true);

    onBase(worker, [](Tables& tables, xnote::storage::Repository& repository) {
        const std::uint64_t rev = repository.get("tables", "items")->rev;
        const xnote::storage::Record row = *repository.get("rows", "items.a");

        tests::tools::expectCode([&] {(void)tables.create("tables", TABLE, ME, "other");}, ExternalCode::StorageReadOnly);
        tests::tools::expectCode([&] {(void)tables.create("rows", rowJson(2), ME, "items.b");}, ExternalCode::StorageReadOnly);
        tests::tools::expectCode([&] {(void)tables.update("rows", "items.a", row.data, row.rev, ME);}, ExternalCode::StorageReadOnly);
        tests::tools::expectCode([&] {(void)tables.remove("rows", "items.a", row.rev, ME);}, ExternalCode::StorageReadOnly);
        tests::tools::expectCode([&] {(void)tables.remove("tables", "items", rev, ME);}, ExternalCode::StorageReadOnly);
        tests::tools::expectCode([&] {(void)tables.retype("items", "budget", "text", "", "", false, "en", rev, ME);}, ExternalCode::StorageReadOnly);
        tests::tools::expectCode([&] {(void)tables.removeColumn("items", "budget", rev, ME);}, ExternalCode::StorageReadOnly);
        tests::tools::expectCode([&] {(void)tables.renameOption("items", "status", "Idea", "Backlog", rev, ME);}, ExternalCode::StorageReadOnly);
        // reading and a dry run work
        EXPECT_EQ(tables.query("items", RowQuery()).total, 1u);
        EXPECT_NO_THROW((void)tables.retype("items", "budget", "text", "", "", true, "en", rev, ME));
        return 0;
    });
}

TEST(TablesReadOnly, SplitOnAReadOnlyBaseWritesNothing) {
    tests::storage::TempBase temp;
    {
        xnote::storage::BaseWorker worker(temp.getFolder());

        worker.submit([](xnote::storage::Repository& repository) {
            (void)repository.create("tables", R"({"name":"Old","columns":[{"id":"name","name":"N","type":"text"}],"views":[{"id":"v","name":"V","type":"table"}],"rows":[{"id":"r1","cells":{"name":"One"}}]})", ME, "old");
        }).get();
    }
    xnote::storage::BaseWorker worker(temp.getFolder(), true);

    EXPECT_THROW((void)onBase(worker, [](Tables& tables, xnote::storage::Repository&) {return tables.split();}), utils::exception::IException);
}

/* ------------------------------- a sealed base ------------------------------- */

TEST(SealedTables, WriteQueryAndSealAgain) {
    tests::storage::TempBase temp(true);
    const xnote::crypto::SecureBuffer passphrase = tests::sealed::secret(tests::sealed::REAL);
    {
        std::unique_ptr<xnote::storage::BaseWorker> worker = xnote::storage::BaseWorker::createSealed(temp.getFolder(), tests::sealed::spec(), passphrase, nullptr);

        (void)onBase(*worker, [](Tables& tables, xnote::storage::Repository&) {
            (void)tables.create("tables", TABLE, ME, "items");
            for (int i = 0; i < 50; i++) (void)tables.create("rows", rowJson(i), ME, "items.r" + std::to_string(i));
            return 0;
        });
        const std::uint64_t rev = onBase(*worker, [](Tables&, xnote::storage::Repository& repository) {return repository.get("tables", "items")->rev;});
        const BulkResult result = onBase(*worker, [rev](Tables& tables, xnote::storage::Repository&) {return tables.retype("items", "budget", "text", "", "", false, "en", rev, ME);});

        EXPECT_EQ(result.rows, 50u); // 0 is a value too
        worker->seal(); // saves now
    }
    xnote::storage::sealed::UnlockResult unlocked;
    std::unique_ptr<xnote::storage::BaseWorker> worker = xnote::storage::BaseWorker::unseal(temp.getFolder(), passphrase, false, unlocked);

    ASSERT_NE(worker, nullptr);
    const xnote::notebook::tables::RowAnswer answer = onBase(*worker, [](Tables& tables, xnote::storage::Repository&) {
        RowQuery query;

        query.filters = std::vector<xnote::notebook::tables::Filter>{RowEngine::parseFilter("status:is:Done")};
        return tables.query("items", query);
    });

    EXPECT_EQ(answer.tableRows, 50u);
    EXPECT_GT(answer.total, 5u);
    EXPECT_NE(answer.rows[0].data.find(R"("budget":")"), std::string::npos) << answer.rows[0].data; // the retype was saved
    // a batch rolled back on a sealed base leaves nothing
    EXPECT_THROW(worker->submit([](xnote::storage::Repository& repository) {
        repository.batch([&] {
            (void)repository.create("rows", "{}", ME, "items.zz");
            throw utils::exception::ErrorException(ExternalCode::StorageConflict, "stop");
        });
    }).get(), utils::exception::ErrorException);
    EXPECT_FALSE(worker->submit([](xnote::storage::Repository& repository) {return repository.get("rows", "items.zz").has_value();}).get());
}
