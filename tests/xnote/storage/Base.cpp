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
##  @file Base.cpp

File Description:
##  Unit tests of the base folder: create, detect, open, lock, read-only, invalid files
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/StorageType.hpp"
#include "xnote/storage/TempBase.hpp"
#include "xnote/storage/Schema.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/storage/Sql.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <sqlite3.h>
#include <fstream>
#include <string>

/* ------------------------------- helpers ------------------------------- */

namespace {

void write_file(const std::filesystem::path& file, const std::string& content)
{
    std::ofstream stream(file, std::ios::binary);

    stream << content;
}

// Run sql on the base file with a plain connection (the base must be closed)
void patch_base(const std::filesystem::path& folder, const std::string& sql)
{
    sqlite3* db = nullptr;

    ASSERT_EQ(sqlite3_open(xnote::storage::sql::utf8(folder / "base.xnote").c_str(), &db), SQLITE_OK);
    xnote::storage::sql::exec(db, sql);
    sqlite3_close_v2(db);
}

}

/* ------------------------------- create ------------------------------- */

TEST(Base, DefaultState) {
    xnote::storage::Base base("/nonexistent.example/base");

    EXPECT_FALSE(base.isOpen());
    EXPECT_FALSE(base.isReadOnly());
    EXPECT_EQ(base.getHandle(), nullptr);
    EXPECT_EQ(base.getKind(), xnote::storage::BaseKind::Open);
    EXPECT_EQ(base.getFolder(), std::filesystem::path("/nonexistent.example/base"));
    base.close(); // closing a closed base does nothing
}

TEST(Base, CreateMakesTheFolder) {
    tests::storage::TempBase temp(true);
    const std::filesystem::path folder = temp.getFolder() / "sub" / "notes";

    xnote::storage::Base::create(folder, xnote::storage::Mode::Vault, "Vault example");
    EXPECT_TRUE(std::filesystem::is_regular_file(folder / "base.xnote"));
    EXPECT_TRUE(std::filesystem::is_directory(folder / "blobs"));
    EXPECT_TRUE(xnote::storage::Base::isBase(folder));
}

TEST(Base, CreateTwice) {
    tests::storage::TempBase temp;

    tests::storage::expectCode([&](void) {xnote::storage::Base::create(temp.getFolder(), xnote::storage::Mode::Notebook, "again");}, utils::exception::ExternalCode::StorageBaseExists);
}

TEST(Base, ModeNames) {
    EXPECT_EQ(xnote::storage::Base::modeName(xnote::storage::Mode::Notebook), "notebook");
    EXPECT_EQ(xnote::storage::Base::modeName(xnote::storage::Mode::Profiler), "profiler");
    EXPECT_EQ(xnote::storage::Base::modeName(xnote::storage::Mode::Vault), "vault");
}

/* ------------------------------- isBase ------------------------------- */

TEST(Base, IsBase) {
    tests::storage::TempBase temp(true);

    EXPECT_FALSE(xnote::storage::Base::isBase(temp.getFolder()));
    write_file(temp.getFolder() / "base.xnote", "not a base");
    EXPECT_FALSE(xnote::storage::Base::isBase(temp.getFolder()));
    write_file(temp.getFolder() / "base.xnote", std::string("XNOTE\0\1rest", 11));
    EXPECT_TRUE(xnote::storage::Base::isBase(temp.getFolder()));
    EXPECT_FALSE(xnote::storage::Base::isBase(temp.getFolder() / "missing"));
}

/* ------------------------------- open ------------------------------- */

TEST(Base, OpenAndClose) {
    tests::storage::TempBase temp;
    xnote::storage::Base base(temp.getFolder());

    base.open();
    EXPECT_TRUE(base.isOpen());
    EXPECT_FALSE(base.isReadOnly());
    EXPECT_NE(base.getHandle(), nullptr);
    EXPECT_EQ(base.getMode(), xnote::storage::Mode::Notebook);
    EXPECT_EQ(base.getName(), "Notes example");
    EXPECT_TRUE(std::filesystem::exists(temp.getFolder() / ".lock"));
    base.open(); // already open: nothing
    base.close();
    EXPECT_FALSE(base.isOpen());
    EXPECT_FALSE(std::filesystem::exists(temp.getFolder() / ".lock"));
    base.open(); // again after a close
    EXPECT_TRUE(base.isOpen());
}

TEST(Base, OpenUsesWal) {
    tests::storage::TempBase temp;
    xnote::storage::Base base(temp.getFolder());

    base.open();

    xnote::storage::Statement statement(base.getHandle(), "PRAGMA journal_mode");

    ASSERT_TRUE(statement.step());
    EXPECT_EQ(statement.text(0), "wal");
}

TEST(Base, NotFound) {
    tests::storage::TempBase temp(true);
    xnote::storage::Base base(temp.getFolder());

    tests::storage::expectCode([&](void) {base.open();}, utils::exception::ExternalCode::StorageBaseNotFound);
    EXPECT_FALSE(base.isOpen());
}

TEST(Base, LockedByASecondOpen) {
    tests::storage::TempBase temp;
    xnote::storage::Base first(temp.getFolder());
    xnote::storage::Base second(temp.getFolder());

    first.open();
    tests::storage::expectCode([&](void) {second.open();}, utils::exception::ExternalCode::StorageBaseLocked);
    tests::storage::expectCode([&](void) {second.open(true);}, utils::exception::ExternalCode::StorageBaseLocked);
    EXPECT_FALSE(second.isOpen());
    first.close();
    second.open();
    EXPECT_TRUE(second.isOpen());
}

TEST(Base, ReadOnly) {
    tests::storage::TempBase temp;
    xnote::storage::Base base(temp.getFolder());

    base.open(true);
    EXPECT_TRUE(base.isReadOnly());
    tests::storage::expectCode([&](void) {xnote::storage::sql::exec(base.getHandle(), "INSERT INTO meta (key, value) VALUES ('x', 1)");}, utils::exception::ExternalCode::StorageReadOnly);
}

TEST(Base, InvalidFiles) {
    tests::storage::TempBase temp(true);
    xnote::storage::Base base(temp.getFolder());

    write_file(temp.getFolder() / "base.xnote", "garbage, not an xnote base");
    tests::storage::expectCode([&](void) {base.open();}, utils::exception::ExternalCode::StorageBaseInvalid);
    write_file(temp.getFolder() / "base.xnote", std::string("XNOTE\0\1sealed", 13));
    tests::storage::expectCode([&](void) {base.open();}, utils::exception::ExternalCode::StorageBaseLocked); // a sealed base: unseal()
    EXPECT_EQ(base.getKind(), xnote::storage::BaseKind::Sealed);
    EXPECT_FALSE(base.isOpen());
    EXPECT_FALSE(std::filesystem::exists(temp.getFolder() / ".lock"));
}

TEST(Base, ForeignSqliteFile) {
    tests::storage::TempBase temp(true);
    xnote::storage::Base base(temp.getFolder());

    patch_base(temp.getFolder(), "CREATE TABLE other (v INTEGER); INSERT INTO other VALUES (1)");
    tests::storage::expectCode([&](void) {base.open();}, utils::exception::ExternalCode::StorageBaseInvalid);
    patch_base(temp.getFolder(), "PRAGMA user_version = 1");
    tests::storage::expectCode([&](void) {base.open();}, utils::exception::ExternalCode::StorageBaseInvalid);
    EXPECT_FALSE(base.isOpen());
    EXPECT_FALSE(std::filesystem::exists(temp.getFolder() / ".lock"));
}

TEST(Base, SchemaTooNew) {
    tests::storage::TempBase temp;
    xnote::storage::Base base(temp.getFolder());

    patch_base(temp.getFolder(), "PRAGMA user_version = " + std::to_string(xnote::storage::Schema::getLatest() + 1));
    tests::storage::expectCode([&](void) {base.open();}, utils::exception::ExternalCode::StorageSchemaTooNew);
    EXPECT_FALSE(base.isOpen());
}

TEST(Base, UnknownMode) {
    tests::storage::TempBase temp;
    xnote::storage::Base base(temp.getFolder());

    patch_base(temp.getFolder(), "UPDATE meta SET value = 'other' WHERE key = 'mode'");
    tests::storage::expectCode([&](void) {base.open();}, utils::exception::ExternalCode::StorageBaseInvalid);
}

TEST(Base, NameKeptAsText) {
    tests::storage::TempBase temp(true);
    xnote::storage::Base base(temp.getFolder() / "b");

    xnote::storage::Base::create(temp.getFolder() / "b", xnote::storage::Mode::Profiler, "007");
    base.open();
    EXPECT_EQ(base.getName(), "007");
    EXPECT_EQ(base.getMode(), xnote::storage::Mode::Profiler);
}
