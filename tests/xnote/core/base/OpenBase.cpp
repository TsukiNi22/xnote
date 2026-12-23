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
##  @file OpenBase.cpp

File Description:
##  Unit tests of the OpenBase: a base folder given by the user, created when free, or the temporary demo base
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/demo/Demo.hpp"
#include "xnote/core/CoreType.hpp"
#include "xnote/core/base/OpenBase.hpp"
#include "xnote/storage/Base.hpp"
#include "tools/ExpectCode.hpp"
#include "tools/TempDir.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

using Code = utils::exception::ExternalCode;

namespace {

// The Options of a run on this folder
xnote::core::Options on(const std::filesystem::path& folder)
{
    xnote::core::Options options;

    options.base = folder;
    return options;
}

} // namespace

/* ------------------------------- command line ------------------------------- */

TEST(OpenBase, NoBaseNorDemoIsRefused) {
    try {
        xnote::core::OpenBase base((xnote::core::Options()));
        ADD_FAILURE() << "Expected an exception";
    } catch (const utils::exception::IException& e) {
        EXPECT_EQ(e.getCode(), utils::exception::InternalCode::InvalidArgument);
    }
}

TEST(OpenBase, DemoAndFolderTogetherIsRefused) {
    tests::tools::TempDir dir;
    xnote::core::Options options = on(dir.path());

    options.demo = true;
    try {
        xnote::core::OpenBase base(options);
        ADD_FAILURE() << "Expected an exception";
    } catch (const utils::exception::IException& e) {
        EXPECT_EQ(e.getCode(), utils::exception::InternalCode::InvalidArgument);
    }
}

/* ------------------------------- folder ------------------------------- */

TEST(OpenBase, EmptyFolderBecomesANotebookBase) {
    tests::tools::TempDir dir;
    const std::filesystem::path folder = dir / "notes";

    {
        xnote::core::OpenBase base(on(folder));

        EXPECT_EQ(base.getInfo().mode, "notebook");
        EXPECT_EQ(base.getInfo().id, "notebook");
        EXPECT_EQ(base.getInfo().name, "notes");
        EXPECT_TRUE(base.getInfo().open);
        EXPECT_FALSE(base.getInfo().readOnly);
        EXPECT_TRUE(base.getTemporary().empty());
    }
    EXPECT_TRUE(xnote::storage::Base::isBase(folder)); // a real base stays
}

TEST(OpenBase, ExistingBaseIsOpenedWithItsRecords) {
    tests::tools::TempDir dir;

    {
        xnote::core::OpenBase base(on(dir.path()));
        (void)base.getStore().create("pages", "a", R"({"title":"A"})", xnote::storage::Author{});
    }

    xnote::core::OpenBase again(on(dir.path()));

    EXPECT_TRUE(again.getStore().get("pages", "a").has_value());
}

TEST(OpenBase, SecondOpenOfTheSameFolderIsLocked) {
    tests::tools::TempDir dir;
    xnote::core::OpenBase first(on(dir.path()));

    tests::tools::expectCode([&] {xnote::core::OpenBase second(on(dir.path()));}, Code::StorageBaseLocked);
}

TEST(OpenBase, FolderWithOtherFilesIsNotTurnedIntoABase) {
    tests::tools::TempDir dir;

    std::ofstream(dir / "notes.txt") << "not a base";
    tests::tools::expectCode([&] {xnote::core::OpenBase base(on(dir.path()));}, Code::StorageBaseNotFound);
    EXPECT_FALSE(xnote::storage::Base::isBase(dir.path()));
}

/* ------------------------------- demo ------------------------------- */

TEST(OpenBase, DemoBaseIsSeededAndDeletedAtTheEnd) {
    std::filesystem::path folder;
    xnote::core::Options options;

    options.demo = true;
    {
        xnote::core::OpenBase base(options);

        folder = base.getTemporary();
        EXPECT_TRUE(std::filesystem::exists(folder / "base.xnote"));
        EXPECT_EQ(base.getInfo().name, "Demo");
        EXPECT_FALSE(base.getInfo().created.empty());
        EXPECT_FALSE(base.getStore().list(xnote::storage::Query{.kind = "pages"}).records.empty());
        EXPECT_FALSE(base.getStore().list(xnote::storage::Query{.kind = "calendar"}).records.empty());
    }
    EXPECT_FALSE(std::filesystem::exists(folder));
}

TEST(OpenBase, TwoDemosDoNotShareAFolder) {
    xnote::core::Options options;

    options.demo = true;

    xnote::core::OpenBase first(options);
    xnote::core::OpenBase second(options);

    EXPECT_NE(first.getTemporary(), second.getTemporary());
}
