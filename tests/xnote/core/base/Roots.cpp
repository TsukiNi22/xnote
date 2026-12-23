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
##  @file Roots.cpp

File Description:
##  Unit tests of the install roots: --bases-dir, the bases folder next to the binary, the user data folder
\**************************************************************/

#include "xnote/core/base/Roots.hpp"
#include "xnote/core/CoreType.hpp"
#include "tools/TempDir.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <cstdlib>
#include <string>

TEST(Roots, TheOptionWins) {
    tests::tools::TempDir program;
    xnote::core::Options options;

    std::filesystem::create_directories(program / "bases");
    options.basesDir = "chosen-example";
    ASSERT_EQ(xnote::core::install_roots(options, program.path()).size(), 1u);
    EXPECT_EQ(xnote::core::install_roots(options, program.path()).front(), "chosen-example");
}

TEST(Roots, TheBasesFolderNextToTheBinaryIsAPortableInstall) {
    tests::tools::TempDir program;

    std::filesystem::create_directories(program / "bases");
    EXPECT_EQ(xnote::core::install_roots(xnote::core::Options(), program.path()).front(), program / "bases");
}

TEST(Roots, WithoutItTheUserDataFolderIsUsed) {
    tests::tools::TempDir program;
    tests::tools::TempDir data;

    #ifndef _WIN32
        ASSERT_EQ(::setenv("XDG_DATA_HOME", data.path().c_str(), 1), 0);
        EXPECT_EQ(xnote::core::install_roots(xnote::core::Options(), program.path()).front(), data.path() / "xnote" / "bases");
        (void)::unsetenv("XDG_DATA_HOME");
    #endif
    EXPECT_EQ(xnote::core::install_roots(xnote::core::Options(), program.path()).size(), 1u);
}

TEST(Roots, TheProgramFolderIsKnownOfARunningBinary) {
    EXPECT_FALSE(xnote::core::program_folder().empty());
    EXPECT_TRUE(std::filesystem::is_directory(xnote::core::program_folder()));
}
