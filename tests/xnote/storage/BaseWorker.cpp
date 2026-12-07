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
##  @file BaseWorker.cpp

File Description:
##  Unit tests of the base worker: jobs in order, results and errors, changes to the listener, stop
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/storage/TempBase.hpp"
#include "xnote/storage/Schema.hpp"
#include "xnote/search/Index.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/storage/Sql.hpp"
#include <gtest/gtest.h>
#include <optional>
#include <future>
#include <thread>
#include <chrono>
#include <string>
#include <vector>
#include <mutex>

#define TEST_WAIT std::chrono::seconds(10) // a job never takes that long: more is a deadlock

/* ------------------------------- helpers ------------------------------- */

namespace {

template<typename T>
T wait(std::future<T>& future)
{
    if (future.wait_for(TEST_WAIT) != std::future_status::ready) {
        ADD_FAILURE() << "the worker did not answer";
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSql, "timeout");
    }
    return future.get();
}

xnote::storage::Record create_page(xnote::storage::Repository& repository, const std::string& id)
{
    return repository.create("pages", "{\"title\":\"x\"}", {"Ada example", false}, id);
}

}

/* ------------------------------- BaseWorker ------------------------------- */

TEST(BaseWorker, SubmitReturnsTheResult) {
    tests::storage::TempBase temp;
    xnote::storage::BaseWorker worker(temp.getFolder());
    std::future<xnote::storage::Record> created = worker.submit([](xnote::storage::Repository& repository) {return create_page(repository, "welcome");});
    std::future<std::optional<xnote::storage::Record>> read = worker.submit([](xnote::storage::Repository& repository) {return repository.get("pages", "welcome");});

    EXPECT_EQ(wait(created).rev, 1u);
    EXPECT_TRUE(wait(read).has_value());
    EXPECT_TRUE(worker.getBase().isOpen());
    EXPECT_EQ(worker.getBase().getName(), "Notes example");
}

TEST(BaseWorker, SubmitVoid) {
    tests::storage::TempBase temp;
    xnote::storage::BaseWorker worker(temp.getFolder());
    std::future<void> done = worker.submit([](xnote::storage::Repository& repository) {repository.setEdges({"pages", "a"}, "link", {{"pages", "b"}});});
    std::future<std::size_t> count = worker.submit([](xnote::storage::Repository& repository) {return repository.getBacklinks({"pages", "b"}).size();});

    EXPECT_NO_THROW(wait(done));
    EXPECT_EQ(wait(count), 1u);
}

TEST(BaseWorker, ErrorInTheFuture) {
    tests::storage::TempBase temp;
    xnote::storage::BaseWorker worker(temp.getFolder());
    std::future<xnote::storage::Record> bad = worker.submit([](xnote::storage::Repository& repository) {return repository.update("pages", "missing", "{}", 1, {});});
    std::future<xnote::storage::Record> good = worker.submit([](xnote::storage::Repository& repository) {return create_page(repository, "after");});

    tests::storage::expectCode([&](void) {(void)wait(bad);}, utils::exception::ExternalCode::StorageNotFound);
    EXPECT_EQ(wait(good).id, "after"); // the worker goes on
}

TEST(BaseWorker, JobsInOrderFromThreads) {
    tests::storage::TempBase temp;
    xnote::storage::BaseWorker worker(temp.getFolder());
    std::vector<std::future<xnote::storage::Record>> results;
    std::mutex lock;
    std::vector<std::thread> threads; // xstyle: ignore LU-THREADS (several submitters at once)

    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&worker, &results, &lock, t](void) {
            for (int i = 0; i < 25; ++i) {
                std::future<xnote::storage::Record> result = worker.submit([t, i](xnote::storage::Repository& repository) {return create_page(repository, "t" + std::to_string(t) + "-" + std::to_string(i));});
                std::lock_guard guard(lock);

                results.push_back(std::move(result));
            }
        });
    }
    for (std::thread& thread: threads)
        thread.join();
    for (std::future<xnote::storage::Record>& result: results)
        EXPECT_EQ(wait(result).rev, 1u);

    std::future<std::uint64_t> number = worker.submit([](xnote::storage::Repository& repository) {return repository.getChangeNumber();});

    EXPECT_EQ(wait(number), 100u);
}

TEST(BaseWorker, ListenerGetsTheChanges) {
    tests::storage::TempBase temp;
    xnote::storage::BaseWorker worker(temp.getFolder());
    std::vector<xnote::storage::Change> changes;
    std::thread::id listenerThread;
    std::thread::id jobThread;

    worker.setListener([&](const xnote::storage::Change& change) {changes.push_back(change); listenerThread = std::this_thread::get_id();});

    std::future<xnote::storage::Record> created = worker.submit([&](xnote::storage::Repository& repository) {jobThread = std::this_thread::get_id(); return create_page(repository, "welcome");});
    std::future<xnote::storage::Record> failed = worker.submit([](xnote::storage::Repository& repository) {return create_page(repository, "welcome");});
    std::future<std::size_t> seen = worker.submit([&](xnote::storage::Repository& repository) {(void)repository; return changes.size();});

    (void)wait(created);
    tests::storage::expectCode([&](void) {(void)wait(failed);}, utils::exception::ExternalCode::StorageConflict);
    EXPECT_EQ(wait(seen), 1u); // published before the next job, a failed write publishes nothing
    ASSERT_EQ(changes.size(), 1u);
    EXPECT_EQ(changes[0].id, "welcome");
    EXPECT_EQ(changes[0].number, 1u);
    EXPECT_EQ(listenerThread, jobThread);
    EXPECT_NE(listenerThread, std::this_thread::get_id());
}

TEST(BaseWorker, ListenerErrorIgnored) {
    tests::storage::TempBase temp;
    xnote::storage::BaseWorker worker(temp.getFolder());

    worker.setListener([](const xnote::storage::Change& change) {(void)change; throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSql, "listener example");});

    std::future<xnote::storage::Record> first = worker.submit([](xnote::storage::Repository& repository) {return create_page(repository, "a");});
    std::future<xnote::storage::Record> second = worker.submit([](xnote::storage::Repository& repository) {return create_page(repository, "b");});

    EXPECT_EQ(wait(first).id, "a");
    EXPECT_EQ(wait(second).id, "b");
}

TEST(BaseWorker, StopFinishesTheQueue) {
    tests::storage::TempBase temp;
    std::vector<std::future<xnote::storage::Record>> results;

    {
        xnote::storage::BaseWorker worker(temp.getFolder());

        for (int i = 0; i < 20; ++i)
            results.push_back(worker.submit([i](xnote::storage::Repository& repository) {return create_page(repository, "p" + std::to_string(i));}));
        worker.stop();
        EXPECT_FALSE(worker.getBase().isOpen());
        tests::storage::expectCode([&](void) {(void)worker.submit([](xnote::storage::Repository& repository) {return repository.getChangeNumber();});}, utils::exception::ExternalCode::StorageBaseClosed);
        worker.stop(); // twice: nothing
    }
    for (std::future<xnote::storage::Record>& result: results)
        EXPECT_EQ(wait(result).rev, 1u);
    EXPECT_FALSE(std::filesystem::exists(temp.getFolder() / ".lock"));
}

TEST(BaseWorker, StopFromAJob) {
    tests::storage::TempBase temp;
    xnote::storage::BaseWorker worker(temp.getFolder());
    std::future<void> stopped = worker.submit([&worker](xnote::storage::Repository& repository) {(void)repository; worker.stop();});

    EXPECT_NO_THROW(wait(stopped));
    tests::storage::expectCode([&](void) {(void)worker.submit([](xnote::storage::Repository& repository) {return repository.getChangeNumber();});}, utils::exception::ExternalCode::StorageBaseClosed);
}

TEST(BaseWorker, OpenErrorInTheConstructor) {
    tests::storage::TempBase temp(true);

    tests::storage::expectCode([&](void) {xnote::storage::BaseWorker worker(temp.getFolder());}, utils::exception::ExternalCode::StorageBaseNotFound);
}

TEST(BaseWorker, LockedBySecondWorker) {
    tests::storage::TempBase temp;
    xnote::storage::BaseWorker worker(temp.getFolder());

    tests::storage::expectCode([&](void) {xnote::storage::BaseWorker second(temp.getFolder());}, utils::exception::ExternalCode::StorageBaseLocked);
}

TEST(BaseWorker, ReadOnly) {
    tests::storage::TempBase temp;
    xnote::storage::BaseWorker worker(temp.getFolder(), true);
    std::future<xnote::storage::Record> created = worker.submit([](xnote::storage::Repository& repository) {return create_page(repository, "a");});

    EXPECT_TRUE(worker.getBase().isReadOnly());
    tests::storage::expectCode([&](void) {(void)wait(created);}, utils::exception::ExternalCode::StorageReadOnly);
}

// 5.Z: a base left with its search index to build (migration 3, a crash in a rebuild) is filled by its worker between the jobs
TEST(BaseWorker, FillsTheSearchIndexWhenIdle) {
    tests::storage::TempBase temp;
    const xnote::storage::Author me{"Ada example", false};

    {
        xnote::storage::Base base(temp.getFolder());

        base.open();
        xnote::storage::Repository repository(base);

        repository.batch([&]() {
            for (int i = 0; i < 1500; ++i)
                repository.create("pages", "{\"title\":\"Plover " + std::to_string(i) + "\"}", me, "p" + std::to_string(i));
        });
        xnote::storage::sql::exec(base.getHandle(), std::string(xnote::storage::Schema::getMigrations()[2])); // the state after the migration
        base.close();
    }
    xnote::storage::BaseWorker worker(temp.getFolder());
    std::future<bool> answered = worker.submitBase([](xnote::storage::Base&) {return true;}); // a request is answered while the fill runs
    const std::chrono::steady_clock::time_point limit = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    std::string state = "building";

    EXPECT_TRUE(wait(answered));
    while (state == "building" && std::chrono::steady_clock::now() < limit) {
        std::future<std::string> read = worker.submitBase([](xnote::storage::Base& base) {return xnote::search::Index::status(base.getHandle(), false).state;});

        state = wait(read);
        if (state == "building") std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    std::future<std::size_t> records = worker.submitBase([](xnote::storage::Base& base) {return xnote::search::Index::status(base.getHandle(), false).records;});

    EXPECT_EQ(state, "ready");
    EXPECT_EQ(wait(records), 1500u);
}
