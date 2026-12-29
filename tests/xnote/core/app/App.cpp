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
##  @file App.cpp

File Description:
##  Unit tests of the App (command line, role, run)
\**************************************************************/

#define _Attribute
#define _Exception
#define _Verbose
#include <utils/utils.hpp>
#include "xnote/core/app/App.hpp"
#include "xnote/ui/Assets.hpp"
#include "tools/TempDir.hpp"
#include <gtest/gtest.h>
#include <string>
#include <vector>

#ifndef XNOTE_VERSION
    #error "XNOTE_VERSION is defined by the CMakeLists.txt (project version)"
#endif

// Parse a command line (argv[0] = xnote added)
static void initApp(xnote::core::App& app, const std::vector<std::string>& args)
{
    std::vector<const char*> argv = {"xnote"};

    for (const std::string& arg: args)
        argv.push_back(arg.c_str());
    argv.push_back(nullptr);
    app.init(static_cast<int>(argv.size() - 1), argv.data());
}

// Code of the exception thrown by init (Undefined when none)
static utils::exception::InternalCode initError(const std::vector<std::string>& args)
{
    xnote::core::App app;

    testing::internal::CaptureStdout(); // help or usage text
    try {
        initApp(app, args);
    } catch (const utils::exception::IException& e) {
        (void)testing::internal::GetCapturedStdout();
        return e.getCode();
    }
    (void)testing::internal::GetCapturedStdout();
    return utils::exception::InternalCode::Undefined;
}

/* ------------------------------- App ------------------------------- */

// The verbose level is global: restored after each test
class AppTest: public ::testing::Test {
    protected:
        utils::verbose::Verbose _verbose = utils::verbose::Verbose::Basic;
        xnote::core::App _app;

        void SetUp(void) override    {this->_verbose = utils::verbose::verbose.load();};
        void TearDown(void) override {utils::verbose::verbose.store(this->_verbose);};
};

/* Init */
TEST_F(AppTest, DefaultOptions) {
    initApp(this->_app, {});
    const xnote::core::Options& options = this->_app.getOptions();

    EXPECT_EQ(options.role, xnote::core::Role::App);
    EXPECT_FALSE(options.base.has_value());
    EXPECT_FALSE(options.webDir.has_value());
    EXPECT_EQ(options.port, 0u);
    EXPECT_FALSE(options.noWindow);
    EXPECT_FALSE(options.demo);
    EXPECT_FALSE(options.licenses);
    EXPECT_FALSE(options.version);
    EXPECT_EQ(this->_app.exit(), OK);
}

TEST_F(AppTest, BaseFolder) {
    initApp(this->_app, {"notes"});

    EXPECT_EQ(this->_app.getOptions().role, xnote::core::Role::App);
    ASSERT_TRUE(this->_app.getOptions().base.has_value());
    EXPECT_EQ(*this->_app.getOptions().base, "notes");
}

TEST_F(AppTest, Serve) {
    initApp(this->_app, {"serve"});

    EXPECT_EQ(this->_app.getOptions().role, xnote::core::Role::Serve);
    EXPECT_FALSE(this->_app.getOptions().base.has_value());
}

TEST_F(AppTest, ServeWithBaseAndPort) {
    initApp(this->_app, {"serve", "notes", "--port", "8080"});

    EXPECT_EQ(this->_app.getOptions().role, xnote::core::Role::Serve);
    ASSERT_TRUE(this->_app.getOptions().base.has_value());
    EXPECT_EQ(*this->_app.getOptions().base, "notes");
    EXPECT_EQ(this->_app.getOptions().port, 8080u);
}

TEST_F(AppTest, ServeFolderGivenAsPath) {
    initApp(this->_app, {"./serve"});

    EXPECT_EQ(this->_app.getOptions().role, xnote::core::Role::App);
    ASSERT_TRUE(this->_app.getOptions().base.has_value());
    EXPECT_EQ(*this->_app.getOptions().base, "./serve");
}

TEST_F(AppTest, Tty) {
    initApp(this->_app, {"--tty", "notes"});

    EXPECT_EQ(this->_app.getOptions().role, xnote::core::Role::Tty);
    ASSERT_TRUE(this->_app.getOptions().base.has_value());
}

TEST_F(AppTest, WindowOptions) {
    tests::tools::TempDir web;
    initApp(this->_app, {"--no-window", "--port", "65535", "--web-dir", web.path().string(), "--demo"});
    const xnote::core::Options& options = this->_app.getOptions();

    EXPECT_TRUE(options.noWindow);
    EXPECT_EQ(options.port, 65535u);
    ASSERT_TRUE(options.webDir.has_value());
    EXPECT_EQ(*options.webDir, web.path());
    EXPECT_TRUE(options.demo);
}

TEST_F(AppTest, InstallFolderAndHeartbeatTtl) {
    initApp(this->_app, {"--no-window", "--bases-dir", "bases-example", "--heartbeat-ttl", "3"});
    const xnote::core::Options& options = this->_app.getOptions();

    ASSERT_TRUE(options.basesDir.has_value());
    EXPECT_EQ(*options.basesDir, "bases-example");
    ASSERT_TRUE(options.heartbeatTtl.has_value());
    EXPECT_EQ(*options.heartbeatTtl, 3u);
}

TEST_F(AppTest, NoInstallFolderNorTtlByDefault) {
    initApp(this->_app, {});
    EXPECT_FALSE(this->_app.getOptions().basesDir.has_value());
    EXPECT_FALSE(this->_app.getOptions().heartbeatTtl.has_value());
}

TEST_F(AppTest, InvalidHeartbeatTtl) {
    EXPECT_EQ(initError({"--heartbeat-ttl", "1"}), utils::exception::InternalCode::FlagOption);
    EXPECT_EQ(initError({"--heartbeat-ttl", "601"}), utils::exception::InternalCode::FlagOption);
    EXPECT_EQ(initError({"--heartbeat-ttl", "ten"}), utils::exception::InternalCode::FlagOption);
}

TEST_F(AppTest, ServeTakesTheInstallFolder) {
    initApp(this->_app, {"serve", "--bases-dir", "bases-example"});
    EXPECT_EQ(this->_app.getOptions().role, xnote::core::Role::Serve);
    ASSERT_TRUE(this->_app.getOptions().basesDir.has_value());
}

TEST_F(AppTest, PortShortFlag) {
    initApp(this->_app, {"-p", "0"});

    EXPECT_EQ(this->_app.getOptions().port, 0u);
}

TEST_F(AppTest, InformationFlags) {
    initApp(this->_app, {"--licenses", "--version"});

    EXPECT_TRUE(this->_app.getOptions().licenses);
    EXPECT_TRUE(this->_app.getOptions().version);
}

TEST_F(AppTest, RunCompletion) {
    initApp(this->_app, {"--completion", "bash"});

    testing::internal::CaptureStdout();
    this->_app.run();
    const std::string out = testing::internal::GetCapturedStdout();
    EXPECT_NE(out.find("--bases-dir"), std::string::npos);
    EXPECT_NE(out.find("serve"), std::string::npos);
    EXPECT_EQ(this->_app.exit(), OK);
}

TEST_F(AppTest, InvalidCompletionShell) {
    EXPECT_EQ(initError({"--completion", "tcsh"}), utils::exception::InternalCode::FlagOption);
}

TEST_F(AppTest, VerboseLevel) {
    initApp(this->_app, {"--verbose", "none"});

    EXPECT_EQ(utils::verbose::verbose.load(), utils::verbose::Verbose::None);
}

/* Init: errors */
TEST_F(AppTest, InvalidPort) {
    for (const char* port: {"65536", "abc", "80a", "99999999999"})
        EXPECT_EQ(initError({"--port", port}), utils::exception::InternalCode::FlagOption) << port;
}

TEST_F(AppTest, MissingWebDir) {
    tests::tools::TempDir root;

    EXPECT_EQ(initError({"--web-dir", (root / "missing").string()}), utils::exception::InternalCode::FlagOption);
}

TEST_F(AppTest, InvalidVerboseLevel) {
    EXPECT_EQ(initError({"--verbose", "loud"}), utils::exception::InternalCode::FlagOption);
}

TEST_F(AppTest, DemoWithBase) {
    EXPECT_EQ(initError({"--demo", "notes"}), utils::exception::InternalCode::InvalidArgument);
}

TEST_F(AppTest, ServeRefusesWindowFlags) {
    EXPECT_NE(initError({"serve", "--tty"}), utils::exception::InternalCode::Undefined);
    EXPECT_NE(initError({"serve", "--no-window"}), utils::exception::InternalCode::Undefined);
}

TEST_F(AppTest, UnknownFlag) {
    EXPECT_NE(initError({"--nope"}), utils::exception::InternalCode::Undefined);
}

TEST_F(AppTest, TwoBases) {
    EXPECT_NE(initError({"notes", "other"}), utils::exception::InternalCode::Undefined);
}

TEST_F(AppTest, HelpExits) {
    xnote::core::App app;

    testing::internal::CaptureStdout();
    try {
        initApp(app, {"--help"});
        (void)testing::internal::GetCapturedStdout();
        FAIL() << "Expected an exception";
    } catch (const utils::exception::IException& e) {
        (void)testing::internal::GetCapturedStdout();
        EXPECT_TRUE(e.isNone());
        EXPECT_EQ(e.getCode(), utils::exception::InternalCode::Exit);
    }
}

/* Run */
TEST_F(AppTest, RunVersion) {
    initApp(this->_app, {"--version"});

    testing::internal::CaptureStdout();
    this->_app.run();
    EXPECT_EQ(testing::internal::GetCapturedStdout(), std::string("xnote v") + XNOTE_VERSION + "\n");
    EXPECT_EQ(this->_app.exit(), OK);
}

TEST_F(AppTest, RunLicenses) {
    initApp(this->_app, {"--licenses"});

    testing::internal::CaptureStdout();
    this->_app.run();
    const std::string out = testing::internal::GetCapturedStdout();
    EXPECT_NE(out.find("SQLite"), std::string::npos);
    EXPECT_NE(out.find("cpp-httplib"), std::string::npos);
}

TEST_F(AppTest, RunTtyWithoutATerminal) {
    // Without a terminal (a test run has none) --tty is a clear error, not a silent exit; the screens are tested in tests/xnote/tty
    xnote::core::App app;

    initApp(app, {"--tty"});
    try {
        app.run();
        ADD_FAILURE() << "Expected an exception";
    } catch (const utils::exception::IException& e) {
        EXPECT_EQ(e.getCode(), static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::TtyNoTerminal));
    }
}

TEST_F(AppTest, RunRefusesAWebDirWithoutIndex) {
    xnote::core::App app;
    tests::tools::TempDir dir; // empty folder: no index.html

    initApp(app, {"--no-window", "--web-dir", dir.path().string()});
    app.setAssets(std::make_shared<xnote::ui::Assets>());
    try {
        app.run();
        ADD_FAILURE() << "Expected an exception";
    } catch (const utils::exception::IException& e) {
        EXPECT_EQ(e.getCode(), static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::UiWebDirInvalid));
    }
}
