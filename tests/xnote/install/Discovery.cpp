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
##  @file Discovery.cpp

File Description:
##  Unit tests of the discovery: folders with a base in the roots, ids of folders
\**************************************************************/

#include "xnote/install/FakeOpener.hpp"
#include "xnote/install/Discovery.hpp"
#include <gtest/gtest.h>
#include <fstream>
#include <string>

using xnote::install::Discovery;

TEST(Discovery, FindsTheFoldersThatHoldABase) {
    tests::install::TempDir root;
    tests::install::FakeOpener opener;

    opener.add(root, "notes", "notebook", 0, "Notes");
    opener.add(root, "b-0123456789ab", "vault", 3, "Otter");
    root.make("empty-folder");
    std::ofstream(root.sub("a-file.txt")) << "x";
    const Discovery discovery(opener, {root.path()});
    const std::vector<xnote::install::BaseEntry> found = discovery.scan();

    ASSERT_EQ(found.size(), 2U);
    EXPECT_EQ(found[0].folder, root.sub("b-0123456789ab"));
    EXPECT_EQ(found[0].alias, "Otter");
    EXPECT_EQ(found[1].folder, root.sub("notes"));
    EXPECT_EQ(found[1].name, "Notes (real)");
}

TEST(Discovery, SealedBasesShowOnlyTheirClearPart) {
    tests::install::TempDir root;
    tests::install::FakeOpener opener;

    opener.add(root, "b-1", "vault", 3, "Otter", "fake passphrase one");
    const std::vector<xnote::install::BaseEntry> found = Discovery(opener, {root.path()}).scan();

    ASSERT_EQ(found.size(), 1U);
    EXPECT_EQ(found[0].alias, "Otter");
    EXPECT_TRUE(found[0].name.empty());
    EXPECT_TRUE(found[0].owner.empty());
    EXPECT_TRUE(found[0].created.empty());
}

TEST(Discovery, SeveralRootsAndTheSameFolderOnce) {
    tests::install::TempDir first;
    tests::install::TempDir second;
    tests::install::FakeOpener opener;

    opener.add(first, "a", "notebook", 0, "A");
    opener.add(second, "b", "notebook", 0, "B");
    EXPECT_EQ(Discovery(opener, {first.path(), second.path()}).scan().size(), 2U);
    EXPECT_EQ(Discovery(opener, {first.path(), first.path()}).scan().size(), 1U);
    EXPECT_EQ(Discovery(opener, {first.path(), first.path() / "." / ""}).scan().size(), 1U);
}

TEST(Discovery, MissingRootAndNoRoot) {
    tests::install::TempDir root;
    tests::install::FakeOpener opener;

    EXPECT_TRUE(Discovery(opener, {}).scan().empty());
    EXPECT_TRUE(Discovery(opener, {root.sub("does-not-exist")}).scan().empty());
    EXPECT_TRUE(Discovery(opener, {root.path()}).scan().empty());
}

TEST(Discovery, ADamagedFolderIsSkipped) {
    tests::install::TempDir root;
    tests::install::FakeOpener opener;

    opener.add(root, "good", "notebook", 0, "Good");
    opener.add(root, "broken", "notebook", 0, "Broken");
    opener.unprobeable.insert(root.sub("broken"));
    const std::vector<xnote::install::BaseEntry> found = Discovery(opener, {root.path()}).scan();

    ASSERT_EQ(found.size(), 1U);
    EXPECT_EQ(found[0].alias, "Good");
}

TEST(Discovery, OnlyTheFirstLevelIsScanned) {
    tests::install::TempDir root;
    tests::install::FakeOpener opener;

    opener.add(root, "outer/inner", "notebook", 0, "Inner");
    EXPECT_TRUE(Discovery(opener, {root.path()}).scan().empty());
}

TEST(Discovery, TheNumberOfFoldersPerRootIsLimited) {
    tests::install::TempDir root;
    tests::install::FakeOpener opener;

    for (int i = 0; i < 6; i++)
        opener.add(root, "f" + std::to_string(i), "notebook", 0, "F" + std::to_string(i));
    EXPECT_EQ(Discovery(opener, {root.path()}, 4).scan().size(), 4U);
    EXPECT_EQ(Discovery(opener, {root.path()}, 100).scan().size(), 6U);
}

#ifndef _WIN32
    TEST(Discovery, SymbolicLinksAreNotFollowed) {
        tests::install::TempDir root;
        tests::install::TempDir elsewhere;
        tests::install::FakeOpener opener;

        opener.add(elsewhere, "base", "notebook", 0, "Base");
        std::filesystem::create_directory_symlink(elsewhere.sub("base"), root.sub("link"));
        EXPECT_TRUE(Discovery(opener, {root.path()}).scan().empty());
    }
#endif

TEST(Discovery, Roots) {
    tests::install::TempDir root;
    tests::install::FakeOpener opener;
    const Discovery discovery(opener, {root.path()});

    ASSERT_EQ(discovery.roots().size(), 1U);
    EXPECT_EQ(discovery.roots()[0], root.path());
}

TEST(Discovery, Slug) {
    EXPECT_EQ(Discovery::slug("notes"), "notes");
    EXPECT_EQ(Discovery::slug("My Notes"), "my-notes");
    EXPECT_EQ(Discovery::slug("  Caf\xc3\xa9 / Trip 2026!  "), "caf-trip-2026");
    EXPECT_EQ(Discovery::slug("---"), "base");
    EXPECT_EQ(Discovery::slug(""), "base");
    EXPECT_EQ(Discovery::slug("a--b"), "a-b");
    EXPECT_EQ(Discovery::slug(std::string(100, 'a')).size(), 64U);
    EXPECT_EQ(Discovery::slug(std::string(63, 'a') + " b"), std::string(63, 'a'));
}

TEST(Discovery, AFolderAddedByHandIsListedWhereverItIsAndOnce) {
    tests::install::TempDir root;
    tests::install::TempDir elsewhere;
    tests::install::FakeOpener opener;

    opener.add(root, "notes", "notebook", 0, "Notes");
    opener.add(elsewhere, "far", "vault", 3, "Otter", "fake passphrase one");
    Discovery discovery(opener, {root.path()});

    discovery.addFolder(elsewhere.sub("far"));
    discovery.addFolder(elsewhere.sub("far")); // twice: once
    discovery.addFolder(root.sub("notes")); // already under a root: once
    discovery.addFolder(root.sub("not-a-base")); // nothing there: skipped
    const std::vector<xnote::install::BaseEntry> found = discovery.scan();

    ASSERT_EQ(found.size(), 2U);
    EXPECT_EQ(found[0].folder, root.sub("notes"));
    EXPECT_EQ(found[1].folder, elsewhere.sub("far"));
    EXPECT_EQ(found[1].alias, "Otter");
}

TEST(Discovery, AnExcludedFolderIsNeverListedEvenThroughAnotherPath) {
    tests::install::TempDir root;
    tests::install::FakeOpener opener;

    opener.add(root, "notes", "notebook", 0, "Notes");
    opener.add(root, "trip", "notebook", 0, "Trip");
    Discovery discovery(opener, {root.path()});

    discovery.exclude(root.sub("notes") / ".." / "notes"); // the real path counts
    const std::vector<xnote::install::BaseEntry> found = discovery.scan();

    ASSERT_EQ(found.size(), 1U);
    EXPECT_EQ(found[0].folder, root.sub("trip"));
}
