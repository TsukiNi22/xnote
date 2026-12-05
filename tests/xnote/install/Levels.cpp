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
##  @file Levels.cpp

File Description:
##  Unit tests of the levels: presets, switches and the rules of each mode
\**************************************************************/

#include "xnote/install/InstallType.hpp"
#include "xnote/install/FakeOpener.hpp"
#include "xnote/install/Levels.hpp"
#include <gtest/gtest.h>

using utils::exception::ExternalCode;
using xnote::install::CreateRequest;
using xnote::install::Levels;

namespace {

CreateRequest request(const std::string& mode, const std::string& preset, const std::optional<bool> encrypted = std::nullopt, const std::optional<bool> sensitive = std::nullopt)
{
    CreateRequest out;

    out.mode = mode;
    out.preset = preset;
    out.encrypted = encrypted;
    out.sensitive = sensitive;
    return out;
}

} // namespace

TEST(Levels, Modes) {
    EXPECT_TRUE(Levels::isMode("notebook"));
    EXPECT_TRUE(Levels::isMode("profiler"));
    EXPECT_TRUE(Levels::isMode("vault"));
    EXPECT_FALSE(Levels::isMode(""));
    EXPECT_FALSE(Levels::isMode("Notebook"));
    EXPECT_FALSE(Levels::isMode("wiki"));
}

TEST(Levels, Flags) {
    EXPECT_FALSE(Levels::encrypted(0));
    EXPECT_FALSE(Levels::sensitive(0));
    EXPECT_TRUE(Levels::encrypted(1));
    EXPECT_FALSE(Levels::sensitive(1));
    EXPECT_FALSE(Levels::encrypted(2));
    EXPECT_TRUE(Levels::sensitive(2));
    EXPECT_TRUE(Levels::encrypted(3));
    EXPECT_TRUE(Levels::sensitive(3));
}

TEST(Levels, NotebookIsOpenOnly) {
    EXPECT_EQ(Levels::resolve(request("notebook", "open")), 0);
    EXPECT_EQ(Levels::resolve(request("notebook", "custom")), 0);
    tests::install::expectCode([] {(void)Levels::resolve(request("notebook", "restricted"));}, ExternalCode::InstallInvalidLevel);
    tests::install::expectCode([] {(void)Levels::resolve(request("notebook", "custom", true, false));}, ExternalCode::InstallInvalidLevel);
    tests::install::expectCode([] {(void)Levels::resolve(request("notebook", "custom", false, true));}, ExternalCode::InstallInvalidLevel);
}

TEST(Levels, VaultIsEncryptedAtLeast) {
    EXPECT_EQ(Levels::resolve(request("vault", "restricted")), 3);
    EXPECT_EQ(Levels::resolve(request("vault", "custom", true, false)), 1);
    EXPECT_EQ(Levels::resolve(request("vault", "custom", true, true)), 3);
    tests::install::expectCode([] {(void)Levels::resolve(request("vault", "open"));}, ExternalCode::InstallInvalidLevel);
    tests::install::expectCode([] {(void)Levels::resolve(request("vault", "custom"));}, ExternalCode::InstallInvalidLevel);
    tests::install::expectCode([] {(void)Levels::resolve(request("vault", "custom", false, true));}, ExternalCode::InstallInvalidLevel);
}

TEST(Levels, ProfilerAcceptsAnyLevel) {
    EXPECT_EQ(Levels::resolve(request("profiler", "open")), 0);
    EXPECT_EQ(Levels::resolve(request("profiler", "restricted")), 3);
    EXPECT_EQ(Levels::resolve(request("profiler", "custom", false, false)), 0);
    EXPECT_EQ(Levels::resolve(request("profiler", "custom", true, false)), 1);
    EXPECT_EQ(Levels::resolve(request("profiler", "custom", false, true)), 2);
    EXPECT_EQ(Levels::resolve(request("profiler", "custom", true, true)), 3);
}

TEST(Levels, SwitchesAreIgnoredOutsideCustom) {
    EXPECT_EQ(Levels::resolve(request("profiler", "open", true, true)), 0);
    EXPECT_EQ(Levels::resolve(request("profiler", "restricted", false, false)), 3);
}

TEST(Levels, UnknownModeAndPreset) {
    tests::install::expectCode([] {(void)Levels::resolve(request("wiki", "open"));}, ExternalCode::ApiBadRequest);
    tests::install::expectCode([] {(void)Levels::resolve(request("", "open"));}, ExternalCode::ApiBadRequest);
    tests::install::expectCode([] {(void)Levels::resolve(request("profiler", "paranoid"));}, ExternalCode::ApiBadRequest);
    tests::install::expectCode([] {(void)Levels::resolve(request("profiler", ""));}, ExternalCode::ApiBadRequest);
}
