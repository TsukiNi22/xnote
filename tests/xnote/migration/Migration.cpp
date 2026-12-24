/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Migration.cpp

File Description:
##  Tests of the change of mode
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/migration/Migration.hpp"
#include "xnote/transfer/Fixtures.hpp"
#include "tools/TempDir.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <string>

namespace migration = xnote::migration;
using utils::exception::ExternalCode;

TEST(Migration, Matrix) {
    EXPECT_EQ(migration::planOf("notebook", "notebook").change, migration::Change::Same);
    EXPECT_EQ(migration::planOf("notebook", "profiler").change, migration::Change::Possible);
    EXPECT_EQ(migration::planOf("profiler", "notebook").change, migration::Change::Possible);
    EXPECT_EQ(migration::planOf("profiler", "vault").change, migration::Change::Impossible);
    EXPECT_EQ(migration::planOf("profiler", "vault").reason, "profiler_vault");
}

TEST(Migration, BackupThenTargetAndTheSourceStays) {
    const tests::tools::TempDir temp;
    tests::api::FakeStore notebook;
    tests::api::FakeStore profiler;
    const xnote::crypto::SecureBuffer password = tests::transfer::secret("fake passphrase for tests");
    const migration::Request request{&password, temp.path() / "backups", true, true};

    tests::transfer::fill(notebook, "notebook");
    const migration::Result result = migration::run(tests::transfer::base(notebook, "notebook"), tests::transfer::base(profiler, "profiler"), request, {});

    EXPECT_TRUE(std::filesystem::exists(result.backup));
    EXPECT_GT(result.report.created, 0u);
    EXPECT_EQ(xnote::transfer::collect(tests::transfer::base(notebook, "notebook"), {}).records.size(), 2u);
}

TEST(Migration, Refusals) {
    const tests::tools::TempDir temp;
    tests::api::FakeStore notebook;
    tests::api::FakeStore other;
    const xnote::crypto::SecureBuffer password = tests::transfer::secret("fake passphrase for tests");

    tests::transfer::fill(notebook, "notebook");
    tests::api::expectCode([&] {static_cast<void>(migration::run(tests::transfer::base(notebook, "notebook"), tests::transfer::base(other, "vault"), {&password, temp.path(), true, true}, {}));}, ExternalCode::MigrationImpossible);
    tests::api::expectCode([&] {static_cast<void>(migration::run(tests::transfer::base(notebook, "notebook"), tests::transfer::base(other, "profiler"), {nullptr, temp.path(), true, true}, {}));}, ExternalCode::TransferPasswordRequired);
    EXPECT_TRUE(xnote::transfer::collect(tests::transfer::base(other, "profiler"), {}).records.empty());
}
