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
##  @file Roles.cpp

File Description:
##  Unit tests
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Roles.hpp"
#include "xnote/install/FakeOpener.hpp"
#include <gtest/gtest.h>
#include <filesystem>

using xnote::install::AppRole;
using xnote::install::RoleFacts;
using xnote::install::Roles;

namespace {

class RolesTest: public ::testing::Test {
    protected:
        tests::install::TempDir _root;
        tests::install::FakeOpener _opener;
        RoleFacts _facts;

        void SetUp(void) override
        {
            this->_facts.program = this->_root.make("program");
        }
};

} // namespace

TEST_F(RolesTest, NoBaseNextToTheBinaryIsTheMainApp) {
    EXPECT_EQ(Roles::detect(this->_facts, this->_opener), AppRole::Main);
    EXPECT_FALSE(Roles::portableFolder(this->_facts).has_value());
}

TEST_F(RolesTest, AnEmptyBasesFolderIsStillTheMainApp) {
    this->_root.make("program/bases");
    EXPECT_EQ(Roles::detect(this->_facts, this->_opener), AppRole::Main);
    EXPECT_EQ(Roles::portableFolder(this->_facts), this->_facts.program / "bases");
}

TEST_F(RolesTest, ABaseInTheBasesFolderNextToTheBinaryIsTheLauncher) {
    this->_opener.add(this->_root, "program/bases/notes", "notebook", 0, "Notes");
    EXPECT_EQ(Roles::detect(this->_facts, this->_opener), AppRole::Launcher);
}

TEST_F(RolesTest, ABaseDirectlyNextToTheBinaryDoesNotCount) {
    this->_opener.add(this->_root, "program/notes", "notebook", 0, "Notes");
    EXPECT_EQ(Roles::detect(this->_facts, this->_opener), AppRole::Main);
}

TEST_F(RolesTest, TheBasesDirOptionIsTheInstallFolderAndMakesALauncher) {
    this->_opener.add(this->_root, "elsewhere/notes", "notebook", 0, "Notes");
    this->_facts.basesDir = this->_root.sub("elsewhere");
    EXPECT_EQ(Roles::detect(this->_facts, this->_opener), AppRole::Launcher);
    EXPECT_EQ(Roles::portableFolder(this->_facts), this->_root.sub("elsewhere"));
    this->_facts.basesDir = this->_root.make("empty"); // pointed at an install: the picker, even an empty one
    EXPECT_EQ(Roles::detect(this->_facts, this->_opener), AppRole::Launcher);
}

TEST_F(RolesTest, ABaseOnTheCommandLineOrTheDemoIsTheLauncher) {
    this->_facts.baseGiven = true;
    EXPECT_EQ(Roles::detect(this->_facts, this->_opener), AppRole::Launcher);
    this->_facts.baseGiven = false;
    this->_facts.demo = true;
    EXPECT_EQ(Roles::detect(this->_facts, this->_opener), AppRole::Launcher);
}

TEST_F(RolesTest, ServeWinsOverEverything) {
    this->_facts.serve = true;
    this->_facts.baseGiven = true;
    EXPECT_EQ(Roles::detect(this->_facts, this->_opener), AppRole::Serve);
}

TEST_F(RolesTest, ANameForTheSession) {
    EXPECT_EQ(Roles::name(AppRole::Main), "main");
    EXPECT_EQ(Roles::name(AppRole::Launcher), "launcher");
    EXPECT_EQ(Roles::name(AppRole::Serve), "serve");
}

TEST_F(RolesTest, AnUnknownProgramFolderHasNoPortableFolder) {
    this->_facts.program.clear();
    EXPECT_FALSE(Roles::portableFolder(this->_facts).has_value());
    EXPECT_EQ(Roles::detect(this->_facts, this->_opener), AppRole::Main);
}
