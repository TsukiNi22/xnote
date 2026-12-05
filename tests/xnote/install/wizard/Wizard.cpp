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
##  @file Wizard.cpp

File Description:
##  Unit tests
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Targets.hpp"
#include "xnote/install/wizard/Wizard.hpp"
#include "xnote/install/FakeOpener.hpp"
#include <condition_variable>
#include <gtest/gtest.h>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <thread>
#include <chrono>
#include <string>
#include <vector>
#include <mutex>

using tests::install::expectCode;
using tests::install::secret;
using utils::exception::ExternalCode;
using xnote::install::TargetOs;
using xnote::install::Wizard;
using xnote::install::WizardRequest;

namespace fs = std::filesystem;

namespace {

std::string read_all(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;

    text << file.rdbuf();
    return text.str();
}

class WizardTest: public ::testing::Test {
    protected:
        tests::install::TempDir _root;
        tests::install::FakeOpener _opener;
        xnote::install::TargetsConfig _config;
        std::unique_ptr<xnote::install::Targets> _targets;
        std::unique_ptr<Wizard> _wizard;
        std::vector<std::string> _stages;

        void put(const fs::path& path, const std::string& text)
        {
            fs::create_directories(path.parent_path());
            std::ofstream(path, std::ios::binary) << text;
        }

        void SetUp(void) override
        {
            this->_config.program = this->_root.make("program");
            this->_config.home = this->_root.make("home");
            this->_config.data = this->_root.sub("data");
            this->_config.mountinfo = this->_root.sub("no-mountinfo");
            this->put(this->_root.sub("program/xnote"), "fake linux binary");
            this->put(this->_root.sub("program/payload/xnote.exe"), "fake windows binary");
            this->rebuild();
        }

        void rebuild(void)
        {
            this->_targets = std::make_unique<xnote::install::Targets>(this->_opener, this->_config);
            this->_wizard = std::make_unique<Wizard>(this->_opener, *this->_targets);
        }

        WizardRequest open(const std::string& name = "Trip notes")
        {
            WizardRequest request;

            request.target = this->_root.sub("install");
            request.base.mode = "notebook";
            request.base.preset = "open";
            request.base.name = name;
            return request;
        }

        WizardRequest restricted(void)
        {
            WizardRequest request;

            request.target = this->_root.sub("install");
            request.base.mode = "vault";
            request.base.preset = "restricted";
            request.base.name = "Accounts";
            request.base.hasPassphrase = true;
            return request;
        }

        xnote::install::WizardResult run(const WizardRequest& request, const std::string& passphrase = "", const std::string& duress = "")
        {
            const xnote::crypto::SecureBuffer pass = secret(passphrase);
            const xnote::crypto::SecureBuffer second = secret(duress);

            return this->_wizard->run(request, passphrase.empty() ? nullptr : &pass, duress.empty() ? nullptr : &second, [this](const std::string& stage, const int) {this->_stages.push_back(stage);});
        }

        bool nothingWritten(void) const {return !fs::exists(this->_root.sub("install"));};
};

} // namespace

/* ------------------------------- run ------------------------------- */

TEST_F(WizardTest, AnOpenBaseWithBothBinariesIsWrittenAndClosed) {
    const xnote::install::WizardResult result = this->run(this->open());

    EXPECT_EQ(result.target, this->_root.sub("install"));
    ASSERT_EQ(result.binaries.size(), 2u);
    EXPECT_EQ(result.binaries[0].os, "linux");
    EXPECT_EQ(result.binaries[1].os, "windows");
    EXPECT_EQ(read_all(this->_root.sub("install/xnote")), "fake linux binary");
    EXPECT_EQ(read_all(this->_root.sub("install/xnote.exe")), "fake windows binary");
    EXPECT_EQ(result.folder, "bases/trip-notes");
    EXPECT_TRUE(fs::is_directory(this->_root.sub("install/bases/trip-notes")));
    EXPECT_EQ(result.base.alias, "Trip notes");
    EXPECT_EQ(result.base.level, 0);
    EXPECT_EQ(this->_opener.locks.load(), 1); // closed at once: nothing stays open here
    #ifdef _WIN32
        EXPECT_EQ(result.launch, this->_root.sub("install/xnote.exe"));
    #else
        EXPECT_EQ(result.launch, this->_root.sub("install/xnote"));
    #endif
}

TEST_F(WizardTest, TheProgressTellsEachStageInOrder) {
    (void)this->run(this->open());
    EXPECT_EQ(this->_stages, (std::vector<std::string>{"folder", "linux", "windows", "base", "sync", "sync"}));
}

TEST_F(WizardTest, AnEncryptedBaseReportsTheKeyStageAndKeepsItsListing) {
    WizardRequest request = this->restricted();

    request.base.preset = "custom";
    request.base.mode = "profiler";
    request.base.encrypted = true;
    request.base.sensitive = false;
    request.base.alias = "Otter";
    request.base.maxFailures = 3;
    const xnote::install::WizardResult result = this->run(request, "fake passphrase one");

    EXPECT_TRUE(std::find(this->_stages.begin(), this->_stages.end(), "key") != this->_stages.end());
    EXPECT_EQ(result.base.kind, "sealed");
    EXPECT_EQ(result.base.alias, "Otter");
    EXPECT_EQ(result.base.level, 1);
    EXPECT_EQ(result.folder.rfind("bases/b-", 0), 0u); // a random id: the folder leaks nothing
    ASSERT_EQ(this->_opener.bases.size(), 1u);
    EXPECT_EQ(this->_opener.bases.begin()->second.maxFailures, 3);
    EXPECT_EQ(this->_opener.locks.load(), 1);
}

TEST_F(WizardTest, ARestrictedBaseWithDuressIsCreatedByTheMainAppWizard) {
    WizardRequest request = this->restricted();

    request.base.hasDuress = true;
    request.base.duressAction = "wipe";
    const xnote::install::WizardResult result = this->run(request, "fake passphrase one", "fake duress passphrase");

    EXPECT_EQ(result.base.level, 3);
    const auto& fake = this->_opener.bases.begin()->second;

    EXPECT_EQ(fake.passphrase, "fake passphrase one");
    EXPECT_EQ(fake.duress, "fake duress passphrase");
    EXPECT_EQ(fake.duressAction, "wipe");
}

TEST_F(WizardTest, OnlyTheBinariesOfTheAskedSystemAreCopied) {
    WizardRequest request = this->open();

    request.os = TargetOs::Windows;
    const xnote::install::WizardResult result = this->run(request);

    ASSERT_EQ(result.binaries.size(), 1u);
    EXPECT_TRUE(fs::exists(this->_root.sub("install/xnote.exe")));
    EXPECT_FALSE(fs::exists(this->_root.sub("install/xnote")));
}

TEST_F(WizardTest, WithOnePayloadOnlyThatSystemIsTheDefault) {
    fs::remove(this->_root.sub("program/payload/xnote.exe"));
    const xnote::install::WizardResult result = this->run(this->open());

    ASSERT_EQ(result.binaries.size(), 1u);
    EXPECT_EQ(result.binaries[0].os, "linux");
}

TEST_F(WizardTest, ABinaryAlreadyThereIsKeptUnlessOverwriteIsAsked) {
    this->put(this->_root.sub("install/xnote"), "older binary");
    const xnote::install::WizardPlan plan = this->_wizard->check(this->open());

    ASSERT_EQ(plan.warnings.size(), 1u);
    EXPECT_EQ(plan.warnings[0].code, "binaries_kept");
    xnote::install::WizardResult result = this->run(this->open());

    EXPECT_TRUE(result.binaries[0].skipped);
    EXPECT_EQ(read_all(this->_root.sub("install/xnote")), "older binary");
    WizardRequest again = this->open("Second notes");

    again.overwriteBinaries = true;
    result = this->run(again);
    EXPECT_FALSE(result.binaries[0].skipped);
    EXPECT_EQ(read_all(this->_root.sub("install/xnote")), "fake linux binary");
}

TEST_F(WizardTest, NoPartFileIsLeftAndTheLinuxBinaryIsExecutable) {
    (void)this->run(this->open());
    EXPECT_FALSE(fs::exists(this->_root.sub("install/xnote.part")));
    EXPECT_FALSE(fs::exists(this->_root.sub("install/xnote.exe.part")));
    #ifndef _WIN32
        EXPECT_NE(fs::status(this->_root.sub("install/xnote")).permissions() & fs::perms::owner_exec, fs::perms::none);
    #endif
}

TEST_F(WizardTest, ASecondBaseJoinsTheInstallAndTheFoldersStayDistinct) {
    (void)this->run(this->open("Trip notes"));
    const xnote::install::WizardResult second = this->run(this->open("Trip notes"));

    EXPECT_EQ(second.folder, "bases/trip-notes-2");
}

/* ------------------------------- refusals ------------------------------- */

TEST_F(WizardTest, NothingIsWrittenWhenTheLevelIsNotAllowed) {
    WizardRequest request = this->open();

    request.base.preset = "restricted"; // notebook accepts level 0 only
    expectCode([&]() {(void)this->run(request, "fake passphrase one");}, ExternalCode::InstallInvalidLevel);
    EXPECT_TRUE(this->nothingWritten());
}

TEST_F(WizardTest, NothingIsWrittenWhenAnEncryptedBaseHasNoPassphrase) {
    expectCode([&]() {(void)this->run(this->restricted());}, ExternalCode::InstallInvalidPassphrase);
    EXPECT_TRUE(this->nothingWritten());
}

TEST_F(WizardTest, TheDuressPassphraseCannotBeThePassphrase) {
    WizardRequest request = this->restricted();

    request.base.hasDuress = true;
    request.base.duressAction = "decoy";
    expectCode([&]() {(void)this->run(request, "fake passphrase one", "fake passphrase one");}, ExternalCode::InstallInvalidPassphrase);
    EXPECT_TRUE(this->nothingWritten());
}

TEST_F(WizardTest, ABadTargetIsRefused) {
    WizardRequest request = this->open();

    request.target = "install";
    expectCode([&]() {(void)this->run(request);}, ExternalCode::InstallInvalidTarget);
    request.target = this->_root.sub("a/b/c"); // the parent does not exist
    expectCode([&]() {(void)this->run(request);}, ExternalCode::InstallInvalidTarget);
    this->put(this->_root.sub("file"), "x");
    request.target = this->_root.sub("file"); // a file
    expectCode([&]() {(void)this->run(request);}, ExternalCode::InstallInvalidTarget);
    request.target = this->_root.sub("x") / ".." / "y";
    expectCode([&]() {(void)this->run(request);}, ExternalCode::InstallInvalidTarget);
}

TEST_F(WizardTest, ARemovableTargetMustBeOnARemovableDrive) {
    WizardRequest request = this->open();

    request.targetKind = "removable";
    expectCode([&]() {(void)this->run(request);}, ExternalCode::InstallInvalidTarget);
    request.targetKind = "usb";
    expectCode([&]() {(void)this->_wizard->check(request);}, ExternalCode::ApiBadRequest);
    EXPECT_TRUE(this->nothingWritten());
}

TEST_F(WizardTest, AMissingPayloadIsRefusedBeforeAnythingIsWritten) {
    fs::remove(this->_root.sub("program/payload/xnote.exe"));
    WizardRequest request = this->open();

    request.os = TargetOs::Both;
    expectCode([&]() {(void)this->run(request);}, ExternalCode::InstallBinaryMissing);
    request.os = TargetOs::Windows;
    expectCode([&]() {(void)this->run(request);}, ExternalCode::InstallBinaryMissing);
    EXPECT_TRUE(this->nothingWritten());
}

TEST_F(WizardTest, NoPayloadAtAllIsRefused) {
    fs::remove(this->_root.sub("program/payload/xnote.exe"));
    fs::remove(this->_root.sub("program/xnote"));
    expectCode([&]() {(void)this->run(this->open());}, ExternalCode::InstallBinaryMissing);
}

/* ------------------------------- check ------------------------------- */

TEST_F(WizardTest, ACheckWritesNothingAndNeedsNoSecret) {
    WizardRequest request = this->restricted(); // encrypted, no passphrase given

    request.base.hasPassphrase = false;
    const xnote::install::WizardPlan plan = this->_wizard->check(request);

    EXPECT_EQ(plan.target, this->_root.sub("install"));
    EXPECT_EQ(plan.os, TargetOs::Both);
    EXPECT_TRUE(this->nothingWritten());
    EXPECT_EQ(this->_opener.bases.size(), 0u);
}

TEST_F(WizardTest, ACheckWarnsWhenTheFolderAlreadyHoldsBases) {
    this->_opener.add(this->_root, "install/bases/notes", "notebook", 0, "Notes");
    const xnote::install::WizardPlan plan = this->_wizard->check(this->open());

    ASSERT_FALSE(plan.warnings.empty());
    EXPECT_EQ(plan.warnings[0].code, "exists");
    EXPECT_EQ(plan.warnings[0].detail, "1");
}

TEST_F(WizardTest, ACheckRefusesWhatCreateRefuses) {
    WizardRequest request = this->open();

    request.base.name.clear();
    expectCode([&]() {(void)this->_wizard->check(request);}, ExternalCode::ApiBadRequest);
}

/* ------------------------------- failure ------------------------------- */

TEST_F(WizardTest, AFailedCreateRemovesWhatTheRunWrote) {
    this->_opener.failCreate = true;
    expectCode([&]() {(void)this->run(this->open());}, ExternalCode::StorageIo);
    EXPECT_TRUE(this->nothingWritten()); // the binaries, the bases folder and the target it created
}

TEST_F(WizardTest, AFailedCreateKeepsAFolderThatWasThereAndItsFiles) {
    this->put(this->_root.sub("install/other.txt"), "mine");
    this->put(this->_root.sub("install/xnote"), "older binary");
    this->_opener.failCreate = true;
    expectCode([&]() {(void)this->run(this->open());}, ExternalCode::StorageIo);
    EXPECT_EQ(read_all(this->_root.sub("install/other.txt")), "mine");
    EXPECT_EQ(read_all(this->_root.sub("install/xnote")), "older binary"); // kept, not copied: not removed
    EXPECT_FALSE(fs::exists(this->_root.sub("install/xnote.exe")));
    EXPECT_FALSE(fs::exists(this->_root.sub("install/bases")));
}

TEST_F(WizardTest, AFailedLastSaveRemovesTheBase) {
    this->_opener.failLock = true;
    expectCode([&]() {(void)this->run(this->open());}, ExternalCode::StorageIo);
    EXPECT_TRUE(this->nothingWritten());
}

/* ------------------------------- one at a time ------------------------------- */

TEST_F(WizardTest, ASecondRunWhileOneIsRunningIsBusy) {
    std::mutex lock;
    std::condition_variable wake;
    bool inside = false;
    bool release = false;
    std::thread first([&]() {
        (void)this->_wizard->run(this->open(), nullptr, nullptr, [&](const std::string& stage, const int) {
            if (stage != "base") return;
            std::unique_lock<std::mutex> guard(lock);

            inside = true;
            wake.notify_all();
            wake.wait_for(guard, std::chrono::seconds(10), [&]() {return release;});
        });
    });

    {
        std::unique_lock<std::mutex> guard(lock);

        ASSERT_TRUE(wake.wait_for(guard, std::chrono::seconds(10), [&]() {return inside;}));
    }
    expectCode([&]() {(void)this->_wizard->run(this->open("Other"), nullptr, nullptr, {});}, ExternalCode::InstallBusy);
    {
        std::lock_guard<std::mutex> guard(lock);

        release = true;
    }
    wake.notify_all();
    first.join();
    EXPECT_NO_THROW((void)this->run(this->open("Third"))); // free again
}

/* ------------------------------- launch ------------------------------- */

TEST_F(WizardTest, LaunchRefusesAFileThatIsGone) {
    xnote::install::WizardResult result;

    expectCode([&]() {Wizard::launch(result);}, ExternalCode::InstallLaunchRefused);
    result.launch = this->_root.sub("nothing");
    expectCode([&]() {Wizard::launch(result);}, ExternalCode::InstallLaunchRefused);
    result.launch = this->_root.path(); // a folder
    expectCode([&]() {Wizard::launch(result);}, ExternalCode::InstallLaunchRefused);
}

#ifndef _WIN32
    TEST_F(WizardTest, LaunchStartsTheBinaryDetachedInItsOwnFolder) {
        xnote::install::WizardResult result;

        this->put(this->_root.sub("copy/xnote"), "#!/bin/sh\npwd > launched.part && mv launched.part launched.txt\n");
        fs::permissions(this->_root.sub("copy/xnote"), fs::perms::owner_all);
        result.launch = this->_root.sub("copy/xnote");
        Wizard::launch(result);
        for (int i = 0; i < 100 && !fs::exists(this->_root.sub("copy/launched.txt")); i++)
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        ASSERT_TRUE(fs::exists(this->_root.sub("copy/launched.txt")));
        EXPECT_FALSE(read_all(this->_root.sub("copy/launched.txt")).empty());
    }
#endif

/* ------------------------------- the WebView2 loader ------------------------------- */

TEST_F(WizardTest, TheLoaderOfTheWindowsWindowIsCopiedBesideTheWindowsBinary) {
    this->put(this->_root.sub("program/payload/WebView2Loader.dll"), "fake loader");
    this->rebuild();
    EXPECT_FALSE(this->_targets->payload().windowsLoader.empty());
    (void)this->run(this->open());
    EXPECT_EQ(read_all(this->_root.sub("install/WebView2Loader.dll")), "fake loader");
    EXPECT_TRUE(fs::is_regular_file(this->_root.sub("install/xnote.exe")));
}

TEST_F(WizardTest, WithoutALoaderInThePackageNothingIsCopiedForIt) {
    EXPECT_TRUE(this->_targets->payload().windowsLoader.empty());
    (void)this->run(this->open());
    EXPECT_FALSE(fs::exists(this->_root.sub("install/WebView2Loader.dll")));
}

TEST_F(WizardTest, ALoaderAlreadyThereIsKeptLikeTheBinaries) {
    this->put(this->_root.sub("program/payload/WebView2Loader.dll"), "fake loader");
    this->put(this->_root.sub("install/WebView2Loader.dll"), "older loader");
    this->rebuild();
    (void)this->run(this->open());
    EXPECT_EQ(read_all(this->_root.sub("install/WebView2Loader.dll")), "older loader");
}
